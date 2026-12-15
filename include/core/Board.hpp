/*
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

#ifndef VENGINE_BOARD_H
#define VENGINE_BOARD_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#ifdef USE_NNUE
#include "eval/nnue/Accumulator.hpp"
#endif

namespace VEngine {

    class Board {
    private:
        uint64_t pieces[6];
        int mailbox[64];

        int sideToMove;
        int enPassantSq;
        int castlingRights;
        int halfMoveClock;
        int fullMoveNumber;
        uint64_t zorbitKey;
        uint64_t pawnKey;
        uint64_t minorKey;
        uint64_t majorKey;
        uint64_t checkersBB;

        uint64_t occupancy[3];

        EvalState evalState;
#ifdef USE_NNUE
        Accumulator accumulator;
#endif

        uint64_t blockersForKing[2];
    public:
        const uint64_t (&getOccupancy() const)[3] { return occupancy; }
        const uint64_t (&getKingBlockers() const)[2] { return blockersForKing; }
        const EvalState& getEvalState() const { return evalState; }
#ifdef USE_NNUE
        const Accumulator& getAccumulator() const { return accumulator; }
#endif

        int getSideToMove() const { return sideToMove; }
        int getEnPassantSq() const { return enPassantSq; }
        int getCastlingRights() const { return castlingRights; }
        int getHalfMoveClock() const { return halfMoveClock; }
        int getFullMoveNumber() const { return fullMoveNumber; }
        uint64_t getZorbitKey() const { return zorbitKey; }
        uint64_t getPawnKey() const { return pawnKey; }
        uint64_t getMinorKey() const { return minorKey; }
        uint64_t getMajorKey() const { return majorKey; }
        uint64_t getCheckersBB() const { return checkersBB; }

        void initZobrist();
        void initKeys();
        void reset();

    private:
        friend class GameHistory;

        GameState* state;
        GameState rootState;

    public:

        Board();

        void parseFen(const std::string& fen);
        std::string toFen() const;
        void makeMove(Move move, GameState& nextState);
        void makeNullMove(GameState& nextState);

        void unmakeMove(Move move);
        void unmakeNullMove();
        int getKingSquare(int color) const;
        uint64_t getPieces(int pieceType, int color) const;
        int getNonPawnMaterial(const Board& board, int color);
        bool isSquareAttacked(int sq, int attackerSide) const;
        bool isSquareAttacked(int sq, int attackerSide, uint64_t occ, uint64_t enemyOcc) const;
        bool isLegalFast(Move m, uint64_t pinned, uint64_t checkers) const;
        // `m` must be legal. `discoverers` must come from discoveredCheckCandidates().
        bool givesCheck(Move m, uint64_t discoverers) const;
        bool givesCheck(Move m) const { return givesCheck(m, discoveredCheckCandidates()); }
        // Only blockersForKing[sideToMove] is kept current by makeMove, so the opponent's
        // blockers are recomputed here.
        uint64_t discoveredCheckCandidates() const {
            return getBlockersForKing(1 - sideToMove) & occupancy[sideToMove];
        }

        // Pieces of either colour that alone stand between `color`'s king and an enemy slider.
        // Inline: it runs at every makeMove and every evaluation.
        uint64_t getBlockersForKing(int color) const {
            const uint64_t king = pieces[King] & occupancy[color];
            if (!king) return 0;
            const int kingSq = Bitboard::getLsb(king);
            const uint64_t enemy = occupancy[1 - color];
            uint64_t snipers = ((Bitboard::getRookAttacks(kingSq, 0ULL) & (pieces[Rook] | pieces[Queen]))
                                | (Bitboard::getBishopAttacks(kingSq, 0ULL) & (pieces[Bishop] | pieces[Queen])))
                               & enemy;
            uint64_t blockers = 0;
            for (; snipers; Bitboard::popLsb(snipers)) {
                const uint64_t b = Bitboard::betweenBB[kingSq][Bitboard::getLsb(snipers)] & occupancy[Both];
                if (b && !(b & (b - 1))) blockers |= b;
            }
            return blockers;
        }
        uint64_t getCheckers(int color) const;
        bool verifyZobrist();
        bool verifyKeys();
        bool isCheck();
        bool isInsufficientMaterial() const;
        bool isThreefoldRepetition() const;
        bool isSearchRepetition(int ply) const;
        uint64_t getAllPieces() const {
            return occupancy[Both];
        }

        inline int getPieceAt(int sq) const { return mailbox[sq]; }
        uint64_t getAttackers(int sq, uint64_t occ) const {
            uint64_t attackers = 0;

            // We use Bitboard:: prefix to call the fast inline functions
            attackers |= Bitboard::getKnightAttacks(sq) & getPieces(Knight, Both);
            attackers |= Bitboard::getKingAttacks(sq) & getPieces(King, Both);
            attackers |= Bitboard::getBishopAttacks(sq, occ) & (getPieces(Bishop, Both) | getPieces(Queen, Both));
            attackers |= Bitboard::getRookAttacks(sq, occ) & (getPieces(Rook, Both) | getPieces(Queen, Both));

            attackers |= Bitboard::getPawnAttacks(sq, Black) & getPieces(Pawn, White);
            attackers |= Bitboard::getPawnAttacks(sq, White) & getPieces(Pawn, Black);

            return attackers & occ;
        }

        private:
        void hashBoard();
        void updateOccupancy();
    };
}

#endif // VENGINE_BOARD_H
