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

#ifndef VENGINE_EVAL_HCE_PLACEMENTFEATURES_H
#define VENGINE_EVAL_HCE_PLACEMENTFEATURES_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/EvaluateConstants.hpp"

// Piece placement terms: outposts, files, trapped pieces, space and material imbalance.
namespace VEngine {

    template<class Sink>
    inline void evaluateOutposts(EvalContext& ctx, Sink& sink) {
        const uint64_t OUTPOST_RANKS[2] = {
            0x0000FFFFFF000000ULL,
            0x000000FFFFFF0000ULL
        };

        for (int c = White; c <= Black; c++) {
            int them = 1 - c;

            uint64_t knightOutposts = ctx.pieces[c][Knight] & OUTPOST_RANKS[c] & ctx.pawnAttacks[c];
            while (knightOutposts) {
                int sq = Bitboard::getLsb(knightOutposts);
                Bitboard::popLsb(knightOutposts);

                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
                uint64_t adjFiles = ((fileMask << 1) & ~0x0101010101010101ULL) | ((fileMask >> 1) & ~0x8080808080808080ULL);
                uint64_t forwardMask = (c == White) ? (sq / 8 == 7 ? 0ULL : ~((1ULL << (8 * (sq / 8 + 1))) - 1)) : (1ULL << (8 * (sq / 8))) - 1;

                if ((ctx.pieces[them][Pawn] & adjFiles & forwardMask) == 0) {

                    sink(knight_outpost, c, 2);
                } else {

                    sink(knight_outpost, c, 1);
                }
            }

            uint64_t bishopOutposts = ctx.pieces[c][Bishop] & OUTPOST_RANKS[c] & ctx.pawnAttacks[c];
            if (bishopOutposts) {
                int cnt = Bitboard::countBits(bishopOutposts);
                sink(bishop_outpost, c, cnt);
            }
        }
    }

    template<class Sink>
    inline void evaluatePositionalFeatures(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;

            if (Bitboard::countBits(ctx.pieces[c][Bishop]) >= 2) {
                sink(bishop_pair, c, 1);
            }

            int rooksSemiOpen = 0;
            uint64_t bb = ctx.pieces[c][Rook];
            while (bb) {
                int sq = Bitboard::getLsb(bb);
                Bitboard::popLsb(bb);
                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
                bool noFriendlyPawn = (ctx.pieces[c][Pawn] & fileMask) == 0;
                bool noEnemyPawn = (ctx.pieces[them][Pawn] & fileMask) == 0;

                if (noFriendlyPawn && noEnemyPawn) {

                    sink(rook_open_file, c, 1);
                } else if (noFriendlyPawn) {
                    rooksSemiOpen++;
                }
            }

            if (rooksSemiOpen == 1) {
                sink(rook_semi_open[0], c, 1);
            } else if (rooksSemiOpen >= 2) {
                sink(rook_semi_open[1], c, 1);
            }

            // Passed pawns with any piece on the square in front of them.
            const uint64_t passed = ctx.passed[c];
            const uint64_t blocked = passed & (c == White ? ctx.occ >> 8 : ctx.occ << 8);
            if (blocked) sink(blocked_passed_pawn_penalty, c, Bitboard::countBits(blocked));
        }
    }

    template<class Sink>
    inline void evaluateTrappedPieces(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {

            uint64_t bishops = ctx.pieces[c][Bishop];
            while (bishops) {
                int sq = Bitboard::getLsb(bishops);
                Bitboard::popLsb(bishops);
                if (c == White) {
                    if (sq == SqA7 && (ctx.pieces[Black][Pawn] & (1ULL << SqB6))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    } else if (sq == SqH7 && (ctx.pieces[Black][Pawn] & (1ULL << SqG6))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    }
                } else {
                    if (sq == SqA2 && (ctx.pieces[White][Pawn] & (1ULL << SqB3))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    } else if (sq == SqH2 && (ctx.pieces[White][Pawn] & (1ULL << SqG3))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    }
                }
            }

            uint64_t knights = ctx.pieces[c][Knight];
            while (knights) {
                int sq = Bitboard::getLsb(knights);
                Bitboard::popLsb(knights);
                if (c == White) {
                    if (sq == SqA8 && ((ctx.pieces[Black][Pawn] & (1ULL << SqA7)) || (ctx.pieces[Black][Pawn] & (1ULL << SqB7)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    } else if (sq == SqH8 && ((ctx.pieces[Black][Pawn] & (1ULL << SqH7)) || (ctx.pieces[Black][Pawn] & (1ULL << SqG7)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    }
                } else {
                    if (sq == SqA1 && ((ctx.pieces[White][Pawn] & (1ULL << SqA2)) || (ctx.pieces[White][Pawn] & (1ULL << SqB2)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    } else if (sq == SqH1 && ((ctx.pieces[White][Pawn] & (1ULL << SqH2)) || (ctx.pieces[White][Pawn] & (1ULL << SqG2)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    }
                }
            }

            uint64_t rooks = ctx.pieces[c][Rook];
            while (rooks) {
                int sq = Bitboard::getLsb(rooks);
                Bitboard::popLsb(rooks);
                if (c == White) {
                    if ((sq == SqH1 || sq == SqG1) && (ctx.kingSq[White] == SqF1 || ctx.kingSq[White] == SqG1)) {
                        sink(trapped_rook_penalty, c, -(1));
                    } else if ((sq == SqA1 || sq == SqB1) && (ctx.kingSq[White] == SqC1 || ctx.kingSq[White] == SqB1)) {
                        sink(trapped_rook_penalty, c, -(1));
                    }
                } else {
                    if ((sq == SqH8 || sq == SqG8) && (ctx.kingSq[Black] == SqF8 || ctx.kingSq[Black] == SqG8)) {
                        sink(trapped_rook_penalty, c, -(1));
                    } else if ((sq == SqA8 || sq == SqB8) && (ctx.kingSq[Black] == SqC8 || ctx.kingSq[Black] == SqB8)) {
                        sink(trapped_rook_penalty, c, -(1));
                    }
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateSpace(EvalContext& ctx, Sink& sink) {
        if (ctx.board.getEvalState().phase < SPACE_MIN_PHASE) return;

        for (int c = White; c <= Black; c++) {
            int minorCount = Bitboard::countBits(ctx.pieces[c][Knight] | ctx.pieces[c][Bishop]);

            uint64_t safeSpace = 0;
            if (c == White) {
                safeSpace = 0x00003C3C3C000000ULL & ~ctx.pawnAttacks[Black] & ~ctx.pieces[White][Pawn];
            } else {
                safeSpace = 0x0000003C3C3C0000ULL & ~ctx.pawnAttacks[White] & ~ctx.pieces[Black][Pawn];
            }
            int spaceCount = Bitboard::countBits(safeSpace);

            sink(space_weight, c, spaceCount * minorCount);
        }
    }

    template<class Sink>
    inline void evaluateImbalance(EvalContext& ctx, Sink& sink) {
        int wPawns = Bitboard::countBits(ctx.pieces[White][Pawn]);
        int bPawns = Bitboard::countBits(ctx.pieces[Black][Pawn]);
        int totalPawns = wPawns + bPawns;

        int pawnDelta = totalPawns - 8;

        for (int c = White; c <= Black; c++) {
            int knights = Bitboard::countBits(ctx.pieces[c][Knight]);
            int bishops = Bitboard::countBits(ctx.pieces[c][Bishop]);
            int rooks = Bitboard::countBits(ctx.pieces[c][Rook]);

            sink(knight_pawn_scaling, c, pawnDelta * knights);
            sink(bishop_pawn_scaling, c, -pawnDelta * bishops);
            sink(rook_pawn_scaling, c, -pawnDelta * rooks);
        }
    }

    template<class Sink>
    inline void evaluatePiecePlacement(EvalContext& ctx, Sink& sink) {
        constexpr uint64_t LONG_DIAGONALS = 0x8040201008040201ULL | 0x0102040810204080ULL;
        constexpr uint64_t CENTER = (1ULL << SqD4) | (1ULL << SqE4) | (1ULL << SqD5) | (1ULL << SqE5);
        constexpr uint64_t LIGHT = 0x55AA55AA55AA55AAULL;
        const uint64_t allPawns = ctx.pieces[White][Pawn] | ctx.pieces[Black][Pawn];

        for (int c = White; c <= Black; c++) {
            const int them = 1 - c;
            const uint64_t seventh = c == White ? 0x00FF000000000000ULL : 0x000000000000FF00ULL;
            const uint64_t eighth = c == White ? 0xFF00000000000000ULL : 0x00000000000000FFULL;
            if (const uint64_t rooks = ctx.pieces[c][Rook] & seventh)
                if ((ctx.pieces[them][King] & eighth) || (ctx.pieces[them][Pawn] & seventh))
                    sink(rook_on_seventh, c, Bitboard::countBits(rooks));

            const uint64_t blockedPawns = c == White
                ? ctx.pieces[c][Pawn] & (ctx.pieces[them][Pawn] >> 8)
                : ctx.pieces[c][Pawn] & (ctx.pieces[them][Pawn] << 8);
            uint64_t bishops = ctx.pieces[c][Bishop];
            while (bishops) {
                const int sq = Bitboard::getLsb(bishops);
                Bitboard::popLsb(bishops);
                if ((LONG_DIAGONALS & (1ULL << sq))
                    && Bitboard::countBits(Bitboard::getBishopAttacks(sq, allPawns) & CENTER) >= 2)
                    sink(bishop_long_diagonal, c, 1);
                const uint64_t sameColour = (LIGHT & (1ULL << sq)) ? LIGHT : ~LIGHT;
                if (const uint64_t rammed = blockedPawns & sameColour)
                    sink(bishop_rammed_pawns, c, Bitboard::countBits(rammed));
                if (const uint64_t xray = Bitboard::getBishopAttacks(sq, 0) & ctx.pieces[them][Pawn])
                    sink(bishop_xray_pawns, c, Bitboard::countBits(xray));
            }

            const uint64_t queens = ctx.pieces[White][Queen] | ctx.pieces[Black][Queen];
            int rooksOnQueenFile = 0;
            for (uint64_t rooks = ctx.pieces[c][Rook]; rooks; rooks &= rooks - 1)
                rooksOnQueenFile += (queens & (0x0101010101010101ULL << (Bitboard::getLsb(rooks) % 8))) != 0;
            if (rooksOnQueenFile) sink(rook_on_queen_file, c, rooksOnQueenFile);

            // A queen deep in the enemy camp, on a square no enemy pawn can ever attack.
            uint64_t enemySpan = ctx.pawnAttacks[them];
            if (them == White) { enemySpan |= enemySpan << 8; enemySpan |= enemySpan << 16; enemySpan |= enemySpan << 32; }
            else               { enemySpan |= enemySpan >> 8; enemySpan |= enemySpan >> 16; enemySpan |= enemySpan >> 32; }
            const uint64_t enemyHalf = c == White ? 0xFFFFFFFF00000000ULL : 0x00000000FFFFFFFFULL;
            if (const uint64_t infiltrated = ctx.pieces[c][Queen] & enemyHalf & ~enemySpan)
                sink(queen_infiltration, c, Bitboard::countBits(infiltrated));
        }
    }

}

#endif // VENGINE_EVAL_HCE_PLACEMENTFEATURES_H
