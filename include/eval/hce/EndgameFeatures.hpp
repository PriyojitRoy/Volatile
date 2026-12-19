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

#ifndef VENGINE_EVAL_HCE_ENDGAMEFEATURES_H
#define VENGINE_EVAL_HCE_ENDGAMEFEATURES_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/EvaluateConstants.hpp"

// Passed-pawn terms that depend on kings and pieces, and endgame-only terms.
namespace VEngine {

    inline uint64_t forwardMask(int sq, int c) {
        const int rank = sq / 8;
        return c == White ? (rank == 7 ? 0ULL : ~((1ULL << (8 * (rank + 1))) - 1))
                          : (1ULL << (8 * rank)) - 1;
    }

    inline int squareDistance(int a, int b) {
        return std::max(std::abs(a % 8 - b % 8), std::abs(a / 8 - b / 8));
    }

    // Passed-pawn terms that depend on kings and pieces (the pawn table only caches pawn-only terms).
    template<class Sink>
    inline void evaluatePassedPawns(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            const int them = 1 - c;
            uint64_t pawns = ctx.passed[c];
            while (pawns) {
                const int sq = Bitboard::getLsb(pawns);
                Bitboard::popLsb(pawns);
                const uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
                const uint64_t forward = forwardMask(sq, c);
                const int rank = sq / 8;

                const int relRank = c == White ? rank : 7 - rank;
                if (relRank < 1 || relRank > 6) continue;
                const int stop = c == White ? sq + 8 : sq - 8;
                sink(passed_own_king_distance[relRank], c, squareDistance(ctx.kingSq[c], stop));
                sink(passed_enemy_king_distance[relRank], c, squareDistance(ctx.kingSq[them], stop));

                const uint64_t path = fileMask & forward;
                if (!(path & ctx.occ))
                    sink(passed_free_path[relRank], c, 1);
                if (!(ctx.occ & (1ULL << stop)) && !(ctx.allAttacks[them] & (1ULL << stop)))
                    sink(passed_safe_advance[relRank], c, 1);
                if (ctx.pawnAttacks[c] & (1ULL << sq))
                    sink(passed_supported[relRank], c, 1);
            }
        }
    }

    // Endgame terms. All endgame-only (MG weight 0), so they fade in with the phase like the eg score.
    template<class Sink>
    inline void evaluateEndgameTerms(EvalContext& ctx, Sink& sink) {
        constexpr uint64_t LIGHT = 0x55AA55AA55AA55AAULL;
        const uint64_t (&passers)[2] = ctx.passed;
        const int phase = ctx.board.getEvalState().phase;

        for (int c = White; c <= Black; c++) {
            const int them = 1 - c;
            const uint64_t myPawns = ctx.pieces[c][Pawn];

            // Rook behind a passed pawn (either colour's), with nothing in between.
            uint64_t rooks = ctx.pieces[c][Rook];
            while (rooks) {
                const int rsq = Bitboard::getLsb(rooks);
                Bitboard::popLsb(rooks);
                const uint64_t fileMask = 0x0101010101010101ULL << (rsq % 8);
                for (int pc = White; pc <= Black; pc++) {
                    uint64_t onFile = passers[pc] & fileMask;
                    while (onFile) {
                        const int psq = Bitboard::getLsb(onFile);
                        Bitboard::popLsb(onFile);
                        const bool behind = pc == White ? rsq < psq : rsq > psq;
                        if (behind && !(Bitboard::betweenBB[rsq][psq] & ctx.occ))
                            sink(endgame_tarrasch_bonus, c, 1);
                    }
                }
            }

            const int lightPawns = Bitboard::countBits(myPawns & LIGHT);
            const int darkPawns = Bitboard::countBits(myPawns & ~LIGHT);
            uint64_t bishops = ctx.pieces[c][Bishop];
            while (bishops) {
                const int sq = Bitboard::getLsb(bishops);
                Bitboard::popLsb(bishops);
                if ((LIGHT & (1ULL << sq)) ? lightPawns >= 4 : darkPawns >= 4)
                    sink(endgame_bad_bishop_penalty, c, -1);
            }

            // Pawn majority on a flank the opponent has (almost) abandoned.
            constexpr uint64_t KINGSIDE = 0xE0E0E0E0E0E0E0E0ULL, QUEENSIDE = 0x0707070707070707ULL;
            for (uint64_t flank : {KINGSIDE, QUEENSIDE}) {
                const int mine = Bitboard::countBits(myPawns & flank);
                const int theirs = Bitboard::countBits(ctx.pieces[them][Pawn] & flank);
                if (mine > theirs && theirs <= 1) sink(endgame_flank_majority_bonus, c, 1);
            }

            const int kingRelRank = c == White ? ctx.kingSq[c] / 8 : 7 - ctx.kingSq[c] / 8;
            if (kingRelRank >= 4) sink(endgame_king_penetration_bonus, c, 1);

            if (myPawns) {
                int nearest = 7;
                uint64_t pawns = myPawns;
                while (pawns) {
                    const int sq = Bitboard::getLsb(pawns);
                    Bitboard::popLsb(pawns);
                    nearest = std::min(nearest, squareDistance(ctx.kingSq[c], sq));
                }
                sink(king_pawn_distance, c, nearest);
            }

            // Rule of the square against a lone king.
            if (phase < 12 && ctx.board.getOccupancy()[them] == ctx.pieces[them][King]) {
                uint64_t pawns = myPawns;
                while (pawns) {
                    const int sq = Bitboard::getLsb(pawns);
                    Bitboard::popLsb(pawns);
                    const int distance = c == White ? 7 - sq / 8 : sq / 8;
                    if (distance < 1 || distance > 3) continue;
                    if (forwardMask(sq, c) & (0x0101010101010101ULL << (sq % 8)) & ctx.occ) continue;
                    const int promotionRank = c == White ? 7 : 0;
                    const int king = ctx.kingSq[them];
                    const int kingDistance = std::max(std::abs(king % 8 - sq % 8), std::abs(king / 8 - promotionRank));
                    const int kingMoves = distance - (ctx.board.getSideToMove() == c ? 1 : 0);
                    if (kingDistance > kingMoves) sink(unstoppable_passer, c, 1);
                }
            }
        }
    }

}

#endif // VENGINE_EVAL_HCE_ENDGAMEFEATURES_H
