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
#include "eval/hce/Evaluate.hpp"
//#define DEBUG_HASH
namespace VEngine {

    extern uint64_t ZOBRIST_PIECES[6][2][64];
    extern uint64_t ZOBRIST_SIDE;
    extern uint64_t ZOBRIST_CASTLING[16];
    extern uint64_t ZOBRIST_EP[64];

    bool Board::isThreefoldRepetition() const {
        return isSearchRepetition(0);
    }

    bool Board::isSearchRepetition(int ply) const {
        int matches = 0;
        const GameState* st = state;

        for (int distance = 1; st && st->previous && distance <= halfMoveClock;
             ++distance, st = st->previous) {
            if (st->movedPiece == None) break;

            if ((distance & 1) == 0 && st->zorbitKey == zorbitKey) {
                if (distance < ply || ++matches >= 2) return true;
            }
        }

        return false;
    }

    bool Board::givesCheck(Move m, uint64_t discoverers) const {
        const int us = sideToMove, them = 1 - sideToMove;
        const int from = m.getFrom(), to = m.getTo(), flags = m.getFlags();
        const int kingSq = getKingSquare(them);
        if (kingSq < 0) return false;
        const uint64_t kingBB = 1ULL << kingSq;
        const uint64_t ourOcc = occupancy[us];

        if (flags == KingCastle || flags == QueenCastle) {
            // Only the castled rook can give check (the king cannot).
            const int rookTo = flags == KingCastle ? from + 1 : from - 1;
            const int rookFrom = flags == KingCastle ? from + 3 : from - 4;
            const uint64_t castleOcc = (occupancy[Both] & ~(1ULL << from) & ~(1ULL << rookFrom))
                                     | (1ULL << to) | (1ULL << rookTo);
            return Bitboard::getRookAttacks(rookTo, castleOcc) & kingBB;
        }
        if (flags == EpCapture) {
            // Removing two pawns can uncover a slider, so recompute slider attacks on the king.
            const int capSq = us == White ? to - 8 : to + 8;
            const uint64_t epOcc = (occupancy[Both] & ~(1ULL << from) & ~(1ULL << capSq)) | (1ULL << to);
            if (Bitboard::getPawnAttacks(to, us) & kingBB) return true;
            const uint64_t diag = (pieces[Bishop] | pieces[Queen]) & ourOcc;
            const uint64_t ortho = (pieces[Rook] | pieces[Queen]) & ourOcc;
            return (Bitboard::getBishopAttacks(kingSq, epOcc) & diag)
                || (Bitboard::getRookAttacks(kingSq, epOcc) & ortho);
        }
        const uint64_t occ = (occupancy[Both] & ~(1ULL << from)) | (1ULL << to);
        const int piece = m.isPromotion() ? (flags & 3) + Knight : getPieceAt(from);

        uint64_t attacks = 0;
        switch (piece) {
            case Pawn:   attacks = Bitboard::getPawnAttacks(to, us); break;
            case Knight: attacks = Bitboard::getKnightAttacks(to); break;
            case Bishop: attacks = Bitboard::getBishopAttacks(to, occ); break;
            case Rook:   attacks = Bitboard::getRookAttacks(to, occ); break;
            case Queen:  attacks = Bitboard::getBishopAttacks(to, occ) | Bitboard::getRookAttacks(to, occ); break;
            default:     break;
        }
        if (attacks & kingBB) return true;

        // Discovered check: the piece leaves a line between one of our sliders and their king.
        return (discoverers & (1ULL << from))
            && !(Bitboard::lineBB[from][kingSq] & (1ULL << to));
    }

    std::string Board::toFen() const {
        static const char symbols[6] = {'p', 'n', 'b', 'r', 'q', 'k'};
        std::string fen;
        for (int rank = 7; rank >= 0; --rank) {
            int empty = 0;
            for (int file = 0; file < 8; ++file) {
                const int sq = rank * 8 + file;
                const int piece = mailbox[sq];
                if (piece == None) { ++empty; continue; }
                if (empty) { fen += char('0' + empty); empty = 0; }
                const bool white = occupancy[White] & (1ULL << sq);
                fen += white ? char(symbols[piece] - 'a' + 'A') : symbols[piece];
            }
            if (empty) fen += char('0' + empty);
            if (rank) fen += '/';
        }
        fen += sideToMove == White ? " w " : " b ";
        std::string rights;
        if (castlingRights & CastlingWhiteKingSide) rights += 'K';
        if (castlingRights & CastlingWhiteQueenSide) rights += 'Q';
        if (castlingRights & CastlingBlackKingSide) rights += 'k';
        if (castlingRights & CastlingBlackQueenSide) rights += 'q';
        fen += rights.empty() ? "-" : rights;
        fen += ' ';
        if (enPassantSq >= 0 && enPassantSq < 64) {
            fen += char('a' + enPassantSq % 8);
            fen += char('1' + enPassantSq / 8);
        } else {
            fen += '-';
        }
        fen += ' ' + std::to_string(halfMoveClock) + ' ' + std::to_string(fullMoveNumber);
        return fen;
    }

    bool Board::isCheck() {
        return checkersBB != 0;
    }

    bool Board::isInsufficientMaterial() const {
        if (pieces[Pawn] || pieces[Rook] || pieces[Queen]) return false;
        int minorCount = Bitboard::countBits(pieces[Knight] | pieces[Bishop]);
        if (minorCount <= 1) return true;
        if (pieces[Knight]) return false;
        return !(pieces[Bishop] & 0x55AA55AA55AA55AAULL) ||
               !(pieces[Bishop] & 0xAA55AA55AA55AA55ULL);
    }


    bool Board::isSquareAttacked(int sq, int attackerSide, uint64_t occ, uint64_t enemyOcc) const {
        uint64_t pawns = pieces[Pawn] & enemyOcc;
        if (attackerSide == White) {
            if (((1ULL << sq) >> 7) & notAFile & pawns) return true;
            if (((1ULL << sq) >> 9) & notHFile & pawns) return true;
        } else {
            if (((1ULL << sq) << 7) & notHFile & pawns) return true;
            if (((1ULL << sq) << 9) & notAFile & pawns) return true;
        }

        if (Bitboard::getKnightAttacks(sq) & pieces[Knight] & enemyOcc) return true;
        
        uint64_t diag = (pieces[Bishop] | pieces[Queen]) & enemyOcc;
        if (diag && (Bitboard::getBishopAttacks(sq, occ) & diag)) return true;
        
        uint64_t ortho = (pieces[Rook] | pieces[Queen]) & enemyOcc;
        if (ortho && (Bitboard::getRookAttacks(sq, occ) & ortho)) return true;
        
        if (Bitboard::getKingAttacks(sq) & pieces[King] & enemyOcc) return true;

        return false;
    }


    bool Board::isSquareAttacked(int sq, int attackerSide) const {
        return isSquareAttacked(sq, attackerSide, occupancy[Both], occupancy[attackerSide]);
    }



    int Board::getKingSquare(int color) const {
        uint64_t kingBB = pieces[King] & occupancy[color];
        return kingBB ? Bitboard::getLsb(kingBB) : -1;
    }

    uint64_t Board::getPieces(int p, int c) const { return pieces[p] & occupancy[c]; }


    uint64_t Board::getBlockersForKing(int color) const {
        int kingSq = getKingSquare(color);
        int enemy = 1 - color;
        uint64_t occ = occupancy[Both];
        
        uint64_t blockers = 0ULL;
        if (kingSq == -1) return 0;
        
        uint64_t snipers = (Bitboard::getRookAttacks(kingSq, 0ULL) & (pieces[Rook] | pieces[Queen]) & occupancy[enemy]) |
                           (Bitboard::getBishopAttacks(kingSq, 0ULL) & (pieces[Bishop] | pieces[Queen]) & occupancy[enemy]);
                           
        while (snipers) {
            int sniperSq = Bitboard::getLsb(snipers);
            Bitboard::popLsb(snipers);
            
            uint64_t b = Bitboard::betweenBB[kingSq][sniperSq] & occ;
            if (b && !(b & (b - 1))) {
                blockers |= b;
            }
        }
        return blockers;
    }

    uint64_t Board::getCheckers(int color) const {
        int kingSq = getKingSquare(color);
        if (kingSq == -1) return 0;
        int enemy = 1 - color;
        uint64_t occ = occupancy[Both];
        uint64_t attackers = 0ULL;
        
        attackers |= Bitboard::getKnightAttacks(kingSq) & pieces[Knight] & occupancy[enemy];
        attackers |= Bitboard::getPawnAttacks(kingSq, color) & pieces[Pawn] & occupancy[enemy];
        attackers |= Bitboard::getBishopAttacks(kingSq, occ) & (pieces[Bishop] | pieces[Queen]) & occupancy[enemy];
        attackers |= Bitboard::getRookAttacks(kingSq, occ) & (pieces[Rook] | pieces[Queen]) & occupancy[enemy];
        
        return attackers;
    }

    bool Board::isLegalFast(Move m, uint64_t pinned, uint64_t checkers) const {
        int from = m.getFrom();
        int to = m.getTo();
        int flags = m.getFlags();
        int piece = getPieceAt(from);
        
        if (piece == King) {
            if (flags == KingCastle || flags == QueenCastle) {
                if (checkers) return false;
                int transitSq = (flags == KingCastle) ? ((sideToMove == White) ? SqF1 : SqF8) : ((sideToMove == White) ? SqD1 : SqD8);
                return !isSquareAttacked(transitSq, 1 - sideToMove) && !isSquareAttacked(to, 1 - sideToMove);
            }
            return !isSquareAttacked(to, 1 - sideToMove, (occupancy[Both] ^ (1ULL << from)) & ~(1ULL << to), occupancy[1 - sideToMove] & ~(1ULL << to));
        }

        if (checkers & (checkers - 1)) return false; // Double check, must move king
        
        if (checkers) {
            int checkerSq = Bitboard::getLsb(checkers);
            uint64_t validSquares = (1ULL << checkerSq) | Bitboard::betweenBB[getKingSquare(sideToMove)][checkerSq];
            if (flags == EpCapture) {
                int capSq = (sideToMove == White) ? to - 8 : to + 8;
                if (!((1ULL << to) & validSquares) && capSq != checkerSq) return false;
            } else {
                if (!((1ULL << to) & validSquares)) return false;
            }
        }
        
        if (flags == EpCapture) {
            int capSq = (sideToMove == White) ? to - 8 : to + 8;
            uint64_t occ = (occupancy[Both] ^ (1ULL << from) ^ (1ULL << capSq)) | (1ULL << to);
            int kingSq = getKingSquare(sideToMove);
            if (kingSq == -1) return false;
            if (Bitboard::getRookAttacks(kingSq, occ) & (pieces[Rook] | pieces[Queen]) & occupancy[1 - sideToMove]) return false;
            if (Bitboard::getBishopAttacks(kingSq, occ) & (pieces[Bishop] | pieces[Queen]) & occupancy[1 - sideToMove]) return false;
        }

        if ((1ULL << from) & pinned) {
            int kingSq = getKingSquare(sideToMove);
            if (kingSq == -1) return false;
            if (!(Bitboard::lineBB[from][kingSq] & (1ULL << to))) return false;
        }

        return true;
    }
}
