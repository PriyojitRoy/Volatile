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

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#ifndef USE_NNUE
#include "eval/hce/Evaluate.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#endif
//#define DEBUG_HASH
namespace VEngine {

    extern uint64_t ZOBRIST_PIECES[6][2][64];
    extern uint64_t ZOBRIST_SIDE;
    extern uint64_t ZOBRIST_CASTLING[16];
    extern uint64_t ZOBRIST_EP[64];
void Board::makeNullMove(GameState& nextState) {
        nextState.previous = state;
        nextState.zorbitKey = zorbitKey;
        nextState.pawnKey = pawnKey;
        nextState.minorKey = minorKey;
        nextState.majorKey = majorKey;
        nextState.checkersBB = checkersBB;
        nextState.blockers[0] = blockersForKing[0];
        nextState.blockers[1] = blockersForKing[1];
        nextState.evalState = evalState;
        nextState.castlingRights = castlingRights;
        nextState.enPassantSq = (enPassantSq == -1) ? 127 : enPassantSq;
        nextState.halfMoveClock = halfMoveClock;
        nextState.capturedPiece = None;
        nextState.movedPiece = None;

#ifdef USE_NNUE
        nextState.accumulator = accumulator;
#endif
        state = &nextState;
        
        zorbitKey ^= ZOBRIST_SIDE;
        if (enPassantSq != SqNone) zorbitKey ^= ZOBRIST_EP[enPassantSq];
        
        enPassantSq = SqNone;
        halfMoveClock++;
        if (sideToMove == Black) fullMoveNumber++;
        sideToMove = 1 - sideToMove;

        checkersBB = getCheckers(sideToMove);
        blockersForKing[sideToMove] = getBlockersForKing(sideToMove);
    }

void Board::unmakeNullMove() {
        if (!state->previous) return;
        GameState* oldState = state;
        state = state->previous;

        sideToMove = 1 - sideToMove;
        if (sideToMove == Black) fullMoveNumber--;

        enPassantSq = (oldState->enPassantSq == 127) ? -1 : oldState->enPassantSq;
        halfMoveClock = oldState->halfMoveClock;
        zorbitKey = oldState->zorbitKey; 

        checkersBB = oldState->checkersBB;
        blockersForKing[0] = oldState->blockers[0];
        blockersForKing[1] = oldState->blockers[1];
    }

void Board::makeMove(Move move, GameState& nextState) {
        const int from = move.getFrom();
        const int to = move.getTo();
        const int flags = move.getFlags();
        const int piece = getPieceAt(from);
        
        if (piece == None) return;

        nextState.previous = state;
        nextState.zorbitKey = zorbitKey;
        nextState.pawnKey = pawnKey;
        nextState.minorKey = minorKey;
        nextState.majorKey = majorKey;
        nextState.checkersBB = checkersBB;
        nextState.blockers[0] = blockersForKing[0];
        nextState.blockers[1] = blockersForKing[1];
        nextState.evalState = evalState;
        nextState.castlingRights = castlingRights;
        nextState.enPassantSq = (enPassantSq == -1) ? 127 : enPassantSq;
        nextState.halfMoveClock = halfMoveClock;
        nextState.capturedPiece = getPieceAt(to);
        nextState.movedPiece = piece;

#ifdef USE_NNUE
        nextState.accumulator = accumulator;
#endif
        state = &nextState;

        int captured = getPieceAt(to);
        int movingColor = sideToMove;

        zorbitKey ^= ZOBRIST_SIDE;
        zorbitKey ^= ZOBRIST_CASTLING[castlingRights];
        if (enPassantSq != SqNone) zorbitKey ^= ZOBRIST_EP[enPassantSq];

        zorbitKey ^= ZOBRIST_PIECES[piece][movingColor][from];
        if (piece == Pawn) {
            pawnKey ^= ZOBRIST_PIECES[Pawn][movingColor][from];
        } else if (piece == Knight || piece == Bishop) {
            minorKey ^= ZOBRIST_PIECES[piece][movingColor][from];
        } else if (piece == Rook || piece == Queen) {
            majorKey ^= ZOBRIST_PIECES[piece][movingColor][from];
        }

        [[maybe_unused]] int tableFrom = (movingColor == White) ? (from ^ 56) : from;
        #ifndef USE_NNUE
        evalState.mg[movingColor] -= PieceValueMG[piece] + unpack_mg(PSQT[piece][tableFrom]);
        evalState.eg[movingColor] -= PieceValueEG[piece] + unpack_eg(PSQT[piece][tableFrom]);
        evalState.phase -= game_phase_increment[piece];
#endif
#ifdef USE_NNUE
            // TODO: Accumulator update (remove/add feature)
#endif
        
        Bitboard::popBit(pieces[piece], from);
        Bitboard::popBit(occupancy[movingColor], from);

        if (flags == EpCapture) {
            int capColor = 1 - movingColor;
            int capSq = (movingColor == White) ? to - 8 : to + 8;
            [[maybe_unused]] int tableCap = (capColor == White) ? (capSq ^ 56) : capSq;

            #ifndef USE_NNUE
            evalState.mg[capColor] -= PieceValueMG[Pawn] + unpack_mg(PSQT[Pawn][tableCap]);
            evalState.eg[capColor] -= PieceValueEG[Pawn] + unpack_eg(PSQT[Pawn][tableCap]);
            evalState.phase -= game_phase_increment[Pawn];
#endif
#ifdef USE_NNUE
            // TODO: Accumulator update (remove/add feature)
#endif
            captured = Pawn;

            Bitboard::popBit(pieces[Pawn], capSq);
            Bitboard::popBit(occupancy[capColor], capSq);
            mailbox[capSq] = None;

            zorbitKey ^= ZOBRIST_PIECES[Pawn][capColor][capSq];
            pawnKey   ^= ZOBRIST_PIECES[Pawn][capColor][capSq];
        }
        else if (captured != None) {
            int capColor = 1 - movingColor;
            [[maybe_unused]] int tableCap = (capColor == White) ? (to ^ 56) : to;

            #ifndef USE_NNUE
            evalState.mg[capColor] -= PieceValueMG[captured] + unpack_mg(PSQT[captured][tableCap]);
            evalState.eg[capColor] -= PieceValueEG[captured] + unpack_eg(PSQT[captured][tableCap]);
            evalState.phase -= game_phase_increment[captured];
#endif
#ifdef USE_NNUE
            // TODO: Accumulator update (remove/add feature)
#endif

            Bitboard::popBit(pieces[captured], to);
            Bitboard::popBit(occupancy[capColor], to);

            zorbitKey ^= ZOBRIST_PIECES[captured][capColor][to];
            if (captured == Pawn) {
                pawnKey ^= ZOBRIST_PIECES[Pawn][capColor][to];
            } else if (captured == Knight || captured == Bishop) {
                minorKey ^= ZOBRIST_PIECES[captured][capColor][to];
            } else if (captured == Rook || captured == Queen) {
                majorKey ^= ZOBRIST_PIECES[captured][capColor][to];
            }
        }

        nextState.capturedPiece = captured;

        int placedPiece = piece;
        if (move.isPromotion()) {
            if (flags == PromotionKnight || flags == PromotionKnightCapture) placedPiece = Knight;
            else if (flags == PromotionBishop || flags == PromotionBishopCapture) placedPiece = Bishop;
            else if (flags == PromotionRook || flags == PromotionRookCapture) placedPiece = Rook;
            else placedPiece = Queen;
        }

        Bitboard::setBit(pieces[placedPiece], to);
        Bitboard::setBit(occupancy[movingColor], to);
        mailbox[from] = None;
        mailbox[to] = placedPiece;

        zorbitKey ^= ZOBRIST_PIECES[placedPiece][movingColor][to];
        if (placedPiece == Pawn) {
            pawnKey ^= ZOBRIST_PIECES[Pawn][movingColor][to];
        } else if (placedPiece == Knight || placedPiece == Bishop) {
            minorKey ^= ZOBRIST_PIECES[placedPiece][movingColor][to];
        } else if (placedPiece == Rook || placedPiece == Queen) {
            majorKey ^= ZOBRIST_PIECES[placedPiece][movingColor][to];
        }

        [[maybe_unused]] int tableTo = (movingColor == White) ? (to ^ 56) : to;
        #ifndef USE_NNUE
        evalState.mg[movingColor] += PieceValueMG[placedPiece] + unpack_mg(PSQT[placedPiece][tableTo]);
        evalState.eg[movingColor] += PieceValueEG[placedPiece] + unpack_eg(PSQT[placedPiece][tableTo]);
        evalState.phase += game_phase_increment[placedPiece];
#endif
#ifdef USE_NNUE
            // TODO: Accumulator update (remove/add feature)
#endif

        if (flags == KingCastle || flags == QueenCastle) {
            int rF, rT;
            if (flags == KingCastle) {
                rF = (movingColor == White) ? SqH1 : SqH8;
                rT = (movingColor == White) ? SqF1 : SqF8;
            } else {
                rF = (movingColor == White) ? SqA1 : SqA8;
                rT = (movingColor == White) ? SqD1 : SqD8;
            }

            [[maybe_unused]] int tableRf = (movingColor == White) ? (rF ^ 56) : rF;
            [[maybe_unused]] int tableRt = (movingColor == White) ? (rT ^ 56) : rT;

            #ifndef USE_NNUE
            evalState.mg[movingColor] -= (PieceValueMG[Rook] + unpack_mg(PSQT[Rook][tableRf]));
            evalState.eg[movingColor] -= (PieceValueEG[Rook] + unpack_eg(PSQT[Rook][tableRf]));
            evalState.mg[movingColor] += (PieceValueMG[Rook] + unpack_mg(PSQT[Rook][tableRt]));
            evalState.eg[movingColor] += (PieceValueEG[Rook] + unpack_eg(PSQT[Rook][tableRt]));
#endif
#ifdef USE_NNUE
            // TODO: Accumulator update (remove/add feature)
#endif

            Bitboard::popBit(pieces[Rook], rF); Bitboard::popBit(occupancy[movingColor], rF);
            Bitboard::setBit(pieces[Rook], rT); Bitboard::setBit(occupancy[movingColor], rT);
            mailbox[rF] = None;
            mailbox[rT] = Rook;

            uint64_t rookXor = ZOBRIST_PIECES[Rook][movingColor][rF] ^ ZOBRIST_PIECES[Rook][movingColor][rT];
            zorbitKey ^= rookXor;
            majorKey  ^= rookXor;
        }

        if (piece == Pawn || captured != None) halfMoveClock = 0;
        else halfMoveClock++;

        enPassantSq = SqNone;
        if (piece == Pawn && flags == DoublePawnPush) {
            int epSq = (movingColor == White) ? from + 8 : from - 8;
            int enemyColor = 1 - movingColor;
            uint64_t enemyPawns = getPieces(Pawn, enemyColor);
            int epRank = (movingColor == White) ? 3 : 4;
            int epFile = to % 8;
            
            bool canCapture = false;
            if (epFile > 0 && (enemyPawns & (1ULL << (epRank * 8 + epFile - 1)))) canCapture = true;
            if (epFile < 7 && (enemyPawns & (1ULL << (epRank * 8 + epFile + 1)))) canCapture = true;
            
            if (canCapture) {
                enPassantSq = epSq;
            }
        }

        if (piece == King)
            castlingRights &= (movingColor == White)
                ? ~(CastlingWhiteKingSide | CastlingWhiteQueenSide)
                : ~(CastlingBlackKingSide | CastlingBlackQueenSide);

        if (from == SqA1 || to == SqA1) castlingRights &= ~CastlingWhiteQueenSide;
        if (from == SqH1 || to == SqH1) castlingRights &= ~CastlingWhiteKingSide;
        if (from == SqA8 || to == SqA8) castlingRights &= ~CastlingBlackQueenSide;
        if (from == SqH8 || to == SqH8) castlingRights &= ~CastlingBlackKingSide;

        occupancy[Both] = occupancy[White] | occupancy[Black];

        if (movingColor == Black) fullMoveNumber++;
        sideToMove = 1 - movingColor;

        zorbitKey ^= ZOBRIST_CASTLING[castlingRights];
        if (enPassantSq != SqNone) zorbitKey ^= ZOBRIST_EP[enPassantSq];

        // Incremental: compute attack info for the new side to move
        checkersBB = getCheckers(sideToMove);
        blockersForKing[sideToMove] = getBlockersForKing(sideToMove);

        #ifdef DEBUG_HASH
        if (!verifyZobrist()) {
            std::cout << "Zobrist Key mismatch after makeMove!\n";

        }
        if(!verifyKeys()){
            std::cout << "Major, Minor or Pawn Key mismatch after makeMove!\n";
        }
        #endif

    }

void Board::unmakeMove(Move move) {
        if (!state->previous) return;
        GameState* oldState = state;
        state = state->previous;

        evalState = oldState->evalState;
#ifdef USE_NNUE
        accumulator = oldState->accumulator;
#endif
        castlingRights = oldState->castlingRights;
        enPassantSq = (oldState->enPassantSq == 127) ? -1 : oldState->enPassantSq;
        halfMoveClock = oldState->halfMoveClock;
        zorbitKey = oldState->zorbitKey;
        
        pawnKey = oldState->pawnKey;
        minorKey = oldState->minorKey;
        majorKey = oldState->majorKey;

        checkersBB = oldState->checkersBB;
        blockersForKing[0] = oldState->blockers[0];
        blockersForKing[1] = oldState->blockers[1];

        sideToMove = 1 - sideToMove;
        if (sideToMove == Black) fullMoveNumber--;

        const int from = move.getFrom();
        const int to = move.getTo();
        const int flags = move.getFlags();

        int placedPiece = oldState->movedPiece;
        if (move.isPromotion()) {
            if (flags == PromotionKnight || flags == PromotionKnightCapture) placedPiece = Knight;
            else if (flags == PromotionBishop || flags == PromotionBishopCapture) placedPiece = Bishop;
            else if (flags == PromotionRook || flags == PromotionRookCapture) placedPiece = Rook;
            else placedPiece = Queen;
        }

        Bitboard::popBit(pieces[placedPiece], to);
        Bitboard::popBit(occupancy[sideToMove], to);

        Bitboard::setBit(pieces[oldState->movedPiece], from);
        Bitboard::setBit(occupancy[sideToMove], from);
        mailbox[to] = None;
        mailbox[from] = oldState->movedPiece;

        if (oldState->capturedPiece != None) {
            int capSq = to;
            if (flags == EpCapture)
                capSq = (sideToMove == White) ? to - 8 : to + 8;

            Bitboard::setBit(pieces[oldState->capturedPiece], capSq);
            Bitboard::setBit(occupancy[1 - sideToMove], capSq);
            mailbox[capSq] = oldState->capturedPiece;
        }

        if (flags == KingCastle) {
            int rF = (sideToMove == White) ? SqH1 : SqH8;
            int rT = (sideToMove == White) ? SqF1 : SqF8;
            Bitboard::popBit(pieces[Rook], rT); Bitboard::popBit(occupancy[sideToMove], rT);
            Bitboard::setBit(pieces[Rook], rF); Bitboard::setBit(occupancy[sideToMove], rF);
            mailbox[rT] = None;
            mailbox[rF] = Rook;
        }
        else if (flags == QueenCastle) {
            int rF = (sideToMove == White) ? SqA1 : SqA8;
            int rT = (sideToMove == White) ? SqD1 : SqD8;
            Bitboard::popBit(pieces[Rook], rT); Bitboard::popBit(occupancy[sideToMove], rT);
            Bitboard::setBit(pieces[Rook], rF); Bitboard::setBit(occupancy[sideToMove], rF);
            mailbox[rT] = None;
            mailbox[rF] = Rook;
        }

        occupancy[Both] = occupancy[White] | occupancy[Black];

        #ifdef DEBUG_HASH
        if (!verifyZobrist()) {
            std::cout << "Zobrist mismatch after unmakeMove!\n";

        }
        if (!verifyKeys()) {
            std::cout << "Keys mismatch after unmakeMove!\n";

        }
        #endif
    }

}
