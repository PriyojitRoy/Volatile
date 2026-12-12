/*
 * SPDX-License-Identifier: MIT
 *
 * MIT License
 *
 * Copyright (c) 2026 Priyojit Roy
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "core/Bitboard.hpp"
#ifdef USE_NNUE
#include "eval/nnue/Network.hpp"
#else
#include "eval/hce/Evaluate.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#endif
//#define DEBUG_HASH
namespace VEngine {

    uint64_t ZOBRIST_PIECES[6][2][64];
    uint64_t ZOBRIST_SIDE;
    uint64_t ZOBRIST_CASTLING[16];
    uint64_t ZOBRIST_EP[64];
void Board::initZobrist() {
        std::mt19937_64 rng(123456789);
        for (int p = 0; p < 6; p++)
            for (int c = 0; c < 2; c++)
                for (int s = 0; s < 64; s++)
                    ZOBRIST_PIECES[p][c][s] = rng();

        ZOBRIST_SIDE = rng();
        for (int i = 0; i < 16; i++) ZOBRIST_CASTLING[i] = rng();
        for (int i = 0; i < 64; i++) ZOBRIST_EP[i] = rng();
    }

void Board::initKeys() {
        pawnKey = minorKey = majorKey = 0ULL;

        for (int sq = 0; sq < 64; sq++) {
            int piece = getPieceAt(sq);
            if (piece != None) {
                int color = (occupancy[White] & (1ULL << sq)) ? White : Black;
                if (piece == Pawn) pawnKey ^= ZOBRIST_PIECES[Pawn][color][sq];
                else if (piece == Knight || piece == Bishop) minorKey ^= ZOBRIST_PIECES[piece][color][sq];
                else if (piece == Rook || piece == Queen) majorKey ^= ZOBRIST_PIECES[piece][color][sq];
            }
        }
    }

    Board::Board() {
        state = &rootState;
        reset();
    }
void Board::reset() {
        for (int i = 0; i < 6; i++) pieces[i] = 0ULL;
        for (int i = 0; i < 3; i++) occupancy[i] = 0ULL;
        for (int i = 0; i < 64; i++) mailbox[i] = None;
        sideToMove = White;
        enPassantSq = SqNone;
        castlingRights = 0;
        halfMoveClock = 0;
        fullMoveNumber = 1;
        zorbitKey = 0;
        evalState.mg[White] = evalState.mg[Black] = 0;
        evalState.eg[White] = evalState.eg[Black] = 0;
        evalState.phase = 0;
        
        rootState.previous = nullptr;
        state = &rootState;

        
        #ifdef USE_NNUE
        accumulator.init(Network::getBiases());
#endif 
        initKeys();
    }

void Board::hashBoard() {
        zorbitKey = 0;
        for (int p = Pawn; p <= King; p++) {
            for (int c = White; c <= Black; c++) {
                uint64_t bb = pieces[p] & occupancy[c];
                while (bb) {
                    int sq = Bitboard::getLsb(bb);
                    zorbitKey ^= ZOBRIST_PIECES[p][c][sq];
                    Bitboard::popLsb(bb);
                }
            }
        }
        if (sideToMove == Black) zorbitKey ^= ZOBRIST_SIDE;
        zorbitKey ^= ZOBRIST_CASTLING[castlingRights];
        if (enPassantSq != SqNone) zorbitKey ^= ZOBRIST_EP[enPassantSq];
    }

bool Board::verifyZobrist() {
        uint64_t currentKey = zorbitKey;
        uint64_t recalculated = 0;
        for (int p = Pawn; p <= King; p++) {
            for (int c = White; c <= Black; c++) {
                uint64_t bb = pieces[p] & occupancy[c];
                while (bb) {
                    int sq = Bitboard::getLsb(bb);
                    recalculated ^= ZOBRIST_PIECES[p][c][sq];
                    Bitboard::popLsb(bb);
                }
            }
        }
        if (sideToMove == Black) recalculated ^= ZOBRIST_SIDE;
        recalculated ^= ZOBRIST_CASTLING[castlingRights];
        if (enPassantSq != SqNone) recalculated ^= ZOBRIST_EP[enPassantSq];
        return currentKey == recalculated;
    }

bool Board::verifyKeys() {
        uint64_t testPawn = 0ULL;
        uint64_t testMinor = 0ULL;
        uint64_t testMajor = 0ULL;

        for (int sq = 0; sq < 64; sq++) {
            int piece = getPieceAt(sq);
            if (piece != None) {
                int color = (occupancy[White] & (1ULL << sq)) ? White : Black;
                
                if (piece == Pawn) {
                    testPawn ^= ZOBRIST_PIECES[Pawn][color][sq];
                } else if (piece == Knight || piece == Bishop) {
                    testMinor ^= ZOBRIST_PIECES[piece][color][sq];
                } else if (piece == Rook || piece == Queen) {
                    testMajor ^= ZOBRIST_PIECES[piece][color][sq];
                }
            }
        }

        bool ok = true;
        if (testPawn != pawnKey) { std::cout << "PawnKey mismatch!\n"; ok = false; }
        if (testMinor != minorKey) { std::cout << "MinorKey mismatch!\n"; ok = false; }
        if (testMajor != majorKey) { std::cout << "MajorKey mismatch!\n"; ok = false; }
        
        return ok;
    }

void Board::parseFen(const std::string& fen) {
        reset(); 
        std::istringstream ss(fen);
        std::string pos, side, castling, ep, half, full;
        if (!(ss >> pos >> side >> castling >> ep)) return;
        if (!(ss >> half >> full)) { half = "0"; full = "1"; }

        int r = 7, f = 0;
        for (char c : pos) {
            if (c == '/') { r--; f = 0; }
            else if (isdigit(c)) { f += (c - '0'); }
            else {
                int sq = r * 8 + f;
                int color = isupper(c) ? White : Black;
                char type = tolower(c);
                int p = (type == 'p') ? Pawn : (type == 'n') ? Knight : (type == 'b') ? Bishop : (type == 'r') ? Rook : (type == 'q') ? Queen : King;
                Bitboard::setBit(pieces[p], sq);
                Bitboard::setBit(occupancy[color], sq);
                mailbox[sq] = p;
                f++;
            }
        }
        occupancy[Both] = occupancy[White] | occupancy[Black];
        sideToMove = (side == "w") ? White : Black;
        castlingRights = 0;
        if (castling != "-") {
            for (char c : castling) {
                if (c == 'K') castlingRights |= CastlingWhiteKingSide;
                else if (c == 'Q') castlingRights |= CastlingWhiteQueenSide;
                else if (c == 'k') castlingRights |= CastlingBlackKingSide;
                else if (c == 'q') castlingRights |= CastlingBlackQueenSide;
            }
        }
        if (ep != "-") {
            int file = ep[0] - 'a', rank = ep[1] - '1';
            enPassantSq = rank * 8 + file;
            
            // Check if en-passant capture is actually possible
            bool valid = false;
            uint64_t epBit = 1ULL << enPassantSq;
            uint64_t pawns = pieces[Pawn] & occupancy[sideToMove];
            const uint64_t notAFile = 0xFEFEFEFEFEFEFEFEULL;
            const uint64_t notHFile = 0x7F7F7F7F7F7F7F7FULL;
            
            if (sideToMove == White) {
                if ((epBit >> 7) & notAFile & pawns) valid = true;
                if ((epBit >> 9) & notHFile & pawns) valid = true;
            } else {
                if ((epBit << 9) & notAFile & pawns) valid = true;
                if ((epBit << 7) & notHFile & pawns) valid = true;
            }
            
            if (!valid) enPassantSq = SqNone;
        }
        halfMoveClock = std::stoi(half);
        fullMoveNumber = std::stoi(full);
        hashBoard();
        initKeys(); 
        evalState.mg[White] = evalState.mg[Black] = 0;
        evalState.eg[White] = evalState.eg[Black] = 0;
        evalState.phase = 0;
            
        for (int p = Pawn; p <= King; p++) {
            for (int c = White; c <= Black; c++) {
                uint64_t bb = pieces[p] & occupancy[c];
                while (bb) {
                    int sq = Bitboard::getLsb(bb);
                    Bitboard::popLsb(bb);
                
                    #ifndef USE_NNUE
                    int tableSq = (c == White) ? (sq ^ 56) : sq;
                
                    evalState.mg[c] += PieceValueMG[p] + unpack_mg(PSQT[p][tableSq]);
                    evalState.eg[c] += PieceValueEG[p] + unpack_eg(PSQT[p][tableSq]);
                    evalState.phase += game_phase_increment[p];
#endif
                }
            }
        }
        
        checkersBB = getCheckers(sideToMove);
        blockersForKing[sideToMove] = getBlockersForKing(sideToMove);
    }

}
