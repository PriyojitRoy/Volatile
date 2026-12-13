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

#ifndef VENGINE_EVAL_HCE_PIECEFEATURES_H
#define VENGINE_EVAL_HCE_PIECEFEATURES_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include "eval/hce/MobilityFeatures.hpp"

namespace VEngine {

    inline EvalContext initContext(const Board& board) {
        EvalContext ctx{board, board.getAllPieces(),
                        {{0}}, {{0}}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
        for (int c = White; c <= Black; c++) {
            for (int p = Pawn; p <= King; p++) ctx.pieces[c][p] = board.getPieces(p, c);
        }
        ctx.kingSq[White] = Bitboard::getLsb(ctx.pieces[White][King]);
        ctx.kingSq[Black] = Bitboard::getLsb(ctx.pieces[Black][King]);
        ctx.kingInner[White] = KING_INNER_RING[ctx.kingSq[White]];
        ctx.kingInner[Black] = KING_INNER_RING[ctx.kingSq[Black]];
        ctx.kingOuter[White] = KING_OUTER_RING[ctx.kingSq[White]];
        ctx.kingOuter[Black] = KING_OUTER_RING[ctx.kingSq[Black]];
        for (int c = White; c <= Black; c++)
            ctx.pinned[c] = board.getBlockersForKing(c) & board.getOccupancy()[c];
        return ctx;
    }

    inline uint64_t getPieceAttacks(int pieceType, int sq, uint64_t occ, int color) {
        switch (pieceType) {
            case Pawn:   return Bitboard::getPawnAttacks(sq, color);
            case Knight: return Bitboard::getKnightAttacks(sq);
            case Bishop: return Bitboard::getBishopAttacks(sq, occ);
            case Rook:   return Bitboard::getRookAttacks(sq, occ);
            case Queen:  return Bitboard::getBishopAttacks(sq, occ) | Bitboard::getRookAttacks(sq, occ);
            case King:   return Bitboard::getKingAttacks(sq);
            default:     return 0;
        }
    }

    template<class Sink>
    inline void generateAttacksAndMobility(EvalContext& ctx, Sink& sink) {
        for (int color = White; color <= Black; ++color)
            ctx.pawnAttacks[color] = mobilityPawnAttacks(ctx.pieces[color][Pawn], color);

        for (int color = White; color <= Black; ++color)
            ctx.mobilityArea[color] = safeMobilityArea(ctx.pieces[color][Pawn],
                ctx.pawnAttacks[1 - color], ctx.occ, color)
                & ~ctx.pieces[color][King] & ~ctx.pieces[color][Queen];

        for (int c = White; c <= Black; c++) {
            int them = 1 - c;
            uint64_t enemyOcc = ctx.board.getOccupancy()[them];
            uint64_t kingInner = ctx.kingInner[them];
            uint64_t kingOuter = ctx.kingOuter[them];
            const uint64_t enemyKingZone = kingInner | kingOuter;
            const uint64_t enemyVulnerableRing = kingInner & ~ctx.pawnAttacks[them];

            for (int p = Pawn; p <= King; p++) {
                uint64_t bb = ctx.pieces[c][p];
                while (bb) {
                    int sq = Bitboard::getLsb(bb);
                    Bitboard::popLsb(bb);

                    uint64_t pieceAttacks;
                    if (p == Pawn) {
                        pieceAttacks = Bitboard::getPawnAttacks(sq, c);
                        ctx.pawnAttacks[c] |= pieceAttacks;
                    } else {
                        pieceAttacks = getPieceAttacks(p, sq, ctx.occ, c);
                        // King safety counts attackers with their full (unpinned) attack sets.
                        if (p != King && (pieceAttacks & enemyKingZone)) {
                            ctx.kingAttackers[them]++;
                            ctx.kingAttackUnits[them] += attack_weights[p];
                            ctx.kingPressure[them] |= pieceAttacks & enemyVulnerableRing;
                        }
                        // A pinned piece can only move (and effectively attack) along the pin line.
                        if (p != King && (ctx.pinned[c] & (1ULL << sq)))
                            pieceAttacks &= Bitboard::lineBB[ctx.kingSq[c]][sq];

                        visitPieceActivity(p, pieceAttacks, ctx.mobilityArea[c], kingInner, kingOuter,
                            [&](PieceActivity feature, int index, int count) {
                                const int32_t* raw = nullptr;
                                switch (feature) {
                                    case PieceActivity::Mobility: raw = &mobilities[p - 1][index]; break;
                                    case PieceActivity::Restricted: raw = &restricted_piece_penalty; break;
                                    case PieceActivity::InnerKingZone: raw = &inner_king_zone_attacks[index]; break;
                                    case PieceActivity::OuterKingZone: raw = &outer_king_zone_attacks[index]; break;
                                }

                                sink(*raw, c, count);
                            });
                    }

                    ctx.attacks[c][p] |= pieceAttacks;
                    ctx.allAttacks[c] |= pieceAttacks;

                    uint64_t activeAttacks = pieceAttacks & enemyOcc;
                    if (activeAttacks) {
                        for (int target = Pawn; target <= King; target++) {
                            if (uint64_t b = activeAttacks & ctx.pieces[them][target]) {
                                int cnt = Bitboard::countBits(b);
                                sink(threats[p][target], c, cnt);
                            }
                        }
                    }
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateThreatMaps(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;
            uint64_t minorAttacks = ctx.attacks[them][Knight] | ctx.attacks[them][Bishop];
            uint64_t majors = ctx.pieces[c][Rook] | ctx.pieces[c][Queen];
            if (uint64_t b = minorAttacks & majors) {
                int cnt = Bitboard::countBits(b);
                sink(minor_threatens_major, c, -(cnt));
            }
            uint64_t hanging = ctx.allAttacks[them] & ~ctx.allAttacks[c];
            for (int p = Pawn; p <= Queen; p++) {
                if (uint64_t b = hanging & ctx.pieces[c][p]) {
                    int cnt = Bitboard::countBits(b);
                    sink(hanging_piece_penalty[p], c, -(cnt));
                    if (c == ctx.board.getSideToMove()) sink(hanging_side_to_move[p], c, cnt);
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateAdvancedThreats(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;

            uint64_t myPawns = ctx.pieces[c][Pawn];
            uint64_t sliders = ctx.pieces[c][Rook] | ctx.pieces[c][Queen];
            while (sliders) {
                int sq = Bitboard::getLsb(sliders);
                sliders &= sliders - 1;
                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);

                uint64_t forwardMask = (c == White) ? (sq / 8 == 7 ? 0ULL : ~((1ULL << (8 * (sq / 8 + 1))) - 1)) : (1ULL << (8 * (sq / 8))) - 1;
                uint64_t pawnsAhead = myPawns & fileMask & forwardMask;

                if (pawnsAhead) {
                    int pawnSq = (c == White) ? Bitboard::getLsb(pawnsAhead) : 63 - __builtin_clzll(pawnsAhead);
                    uint64_t enemyPawns = ctx.pieces[them][Pawn];
                    uint64_t adjFiles = ((fileMask << 1) & ~0x0101010101010101ULL) | ((fileMask >> 1) & ~0x8080808080808080ULL);
                    uint64_t forwardPawnMask = (c == White) ? ~((1ULL << (8 * (pawnSq / 8 + 1))) - 1) : (1ULL << (8 * (pawnSq / 8))) - 1;
                    if ((enemyPawns & (fileMask | adjFiles) & forwardPawnMask) == 0) {
                        sink(slider_behind_pawn, c, 1);
                    }
                }
            }

            uint64_t pushedPawns = (c == White) ? (myPawns << 8) : (myPawns >> 8);
            pushedPawns &= ~ctx.occ;
            uint64_t safePushes = pushedPawns & ~ctx.allAttacks[them];

            if (safePushes) {
                uint64_t pushAttacks = VEngine::Bitboard::getPawnAttacksBB(safePushes, c);

                uint64_t enemyMinors = ctx.pieces[them][Knight] | ctx.pieces[them][Bishop];
                if (pushAttacks & enemyMinors) {
                    int threatCount = Bitboard::countBits(pushAttacks & enemyMinors);
                    sink(safe_pawn_push_threat, c, threatCount);
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateKingSafety(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;
            const int ksq = ctx.kingSq[c];
            const uint64_t kingZone = ctx.kingInner[c] | ctx.kingOuter[c];
            // Gathered in generateAttacksAndMobility.
            const uint64_t pressure = ctx.kingPressure[c];
            int attackUnits = ctx.kingAttackUnits[c];
            const int attackers = ctx.kingAttackers[c];
            if (attackers >= 2) {
                attackUnits += std::min(3, Bitboard::countBits(pressure));
                // Without a queen the attack is far less dangerous: use a lower table slot.
                if (!ctx.pieces[them][Queen]) attackUnits /= 2;
                const int32_t& penalty = safety_table[std::min(99, attackUnits)];
                sink(penalty, c, 1);
            }

            // Safe checks: checking squares the enemy can reach that we do not defend.
            const uint64_t safe = ~ctx.board.getOccupancy()[them] & ~ctx.allAttacks[c];
            const uint64_t bishopRays = Bitboard::getBishopAttacks(ksq, ctx.occ);
            const uint64_t rookRays = Bitboard::getRookAttacks(ksq, ctx.occ);
            const uint64_t knightChecks = Bitboard::getKnightAttacks(ksq) & ctx.attacks[them][Knight] & safe;
            const uint64_t bishopChecks = bishopRays & ctx.attacks[them][Bishop] & safe;
            const uint64_t rookChecks = rookRays & ctx.attacks[them][Rook] & safe;
            const uint64_t queenChecks = (bishopRays | rookRays) & ctx.attacks[them][Queen] & safe
                                       & ~bishopChecks & ~rookChecks;
            const uint64_t checks[4] = {knightChecks, bishopChecks, rookChecks, queenChecks};
            for (int i = 0; i < 4; ++i)
                if (checks[i]) sink(king_safe_checks[i], c, Bitboard::countBits(checks[i]));

            // Weak squares: attacked by the enemy, defended by nothing but the king.
            const uint64_t defended = ctx.attacks[c][Pawn] | ctx.attacks[c][Knight] | ctx.attacks[c][Bishop]
                                    | ctx.attacks[c][Rook] | ctx.attacks[c][Queen];
            if (const uint64_t weak = ctx.kingInner[c] & ctx.allAttacks[them] & ~defended)
                sink(king_weak_squares, c, Bitboard::countBits(weak));

            if (const uint64_t minors = (ctx.pieces[c][Knight] | ctx.pieces[c][Bishop]) & kingZone)
                sink(king_minor_defenders, c, Bitboard::countBits(minors));
        }
    }

        template<class Sink>
    inline void evaluatePawnStorm(EvalContext& ctx, Sink& sink) {
        uint64_t stormMask[2] = {
            (ctx.kingSq[White] % 8 < 4) ? 0xF0F0F0F0F0F0F0F0ULL : 0x0F0F0F0F0F0F0F0FULL,
            (ctx.kingSq[Black] % 8 < 4) ? 0xF0F0F0F0F0F0F0F0ULL : 0x0F0F0F0F0F0F0F0FULL
        };

        for (int c = White; c <= Black; c++) {
            uint64_t bb = ctx.pieces[c][Pawn];
            while (bb) {
                int sq = Bitboard::getLsb(bb);
                Bitboard::popLsb(bb);
                if ((1ULL << sq) & stormMask[c]) {
                    int tableSq = (c == White) ? (sq ^ 56) : sq;
                    const int32_t& raw_storm = pawn_storm[tableSq];
                    sink(raw_storm, c, 1);
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateKingShelter(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int ksq = ctx.kingSq[c];
            int kFile = ksq % 8;

            if (kFile >= 3 && kFile <= 4) continue;

            uint64_t myPawns = ctx.pieces[c][Pawn];

            for (int f = std::max(0, kFile - 1); f <= std::min(7, kFile + 1); f++) {
                uint64_t fileMask = 0x0101010101010101ULL << f;
                uint64_t pawnsOnFile = myPawns & fileMask;

                int rankIdx = 0;
                if (pawnsOnFile) {
                    int psq = (c == White) ? Bitboard::getLsb(pawnsOnFile) : 63 - __builtin_clzll(pawnsOnFile);
                    int rank = psq / 8;
                    rankIdx = (c == White) ? rank : 7 - rank;
                }

                sink(shelter_penalty[rankIdx], c, -(1));
            }
        }
    }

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

            uint64_t pawns = ctx.pieces[c][Pawn];
            uint64_t enemyPawns = ctx.pieces[them][Pawn];
            while (pawns) {
                int sq = Bitboard::getLsb(pawns);
                Bitboard::popLsb(pawns);

                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
                uint64_t adjMask = ((fileMask << 1) & ~0x0101010101010101ULL) | ((fileMask >> 1) & ~0x8080808080808080ULL);
                uint64_t forwardMask = (c == White) ? (sq / 8 == 7 ? 0ULL : ~((1ULL << (8 * (sq / 8 + 1))) - 1)) : (1ULL << (8 * (sq / 8))) - 1;

                bool isPassed = (enemyPawns & (fileMask | adjMask) & forwardMask) == 0;
                if (isPassed) {

                    int frontSq = (c == White) ? sq + 8 : sq - 8;
                    if (frontSq >= 0 && frontSq < 64 && (ctx.occ & (1ULL << frontSq))) {
                        sink(blocked_passed_pawn_penalty, c, 1);
                    }
                }
            }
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
            }
        }
    }

    inline uint64_t forwardMask(int sq, int c) {
        const int rank = sq / 8;
        return c == White ? (rank == 7 ? 0ULL : ~((1ULL << (8 * (rank + 1))) - 1))
                          : (1ULL << (8 * rank)) - 1;
    }

    inline uint64_t passedPawns(const EvalContext& ctx, int c) {
        uint64_t passed = 0, pawns = ctx.pieces[c][Pawn];
        while (pawns) {
            const int sq = Bitboard::getLsb(pawns);
            Bitboard::popLsb(pawns);
            const uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
            const uint64_t adjacent = ((fileMask << 1) & ~0x0101010101010101ULL)
                                    | ((fileMask >> 1) & ~0x8080808080808080ULL);
            if (!(ctx.pieces[1 - c][Pawn] & (fileMask | adjacent) & forwardMask(sq, c))) passed |= 1ULL << sq;
        }
        return passed;
    }

    inline int squareDistance(int a, int b) {
        return std::max(std::abs(a % 8 - b % 8), std::abs(a / 8 - b / 8));
    }

    // Passed-pawn terms that depend on kings and pieces (the pawn table only caches pawn-only terms).
    template<class Sink>
    inline void evaluatePassedPawns(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            const int them = 1 - c;
            uint64_t pawns = passedPawns(ctx, c);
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
        const uint64_t passers[2] = {passedPawns(ctx, White), passedPawns(ctx, Black)};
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

    template<class Sink>
    inline void visitPieceFeatures(EvalContext& ctx, Sink& sink) {
        sink(tempo, ctx.board.getSideToMove(), 1);
        generateAttacksAndMobility(ctx, sink);
        evaluatePassedPawns(ctx, sink);
        evaluatePawnStorm(ctx, sink);
        evaluateKingShelter(ctx, sink);
        evaluateOutposts(ctx, sink);
        evaluatePositionalFeatures(ctx, sink);
        evaluatePiecePlacement(ctx, sink);
        evaluateEndgameTerms(ctx, sink);
        evaluateTrappedPieces(ctx, sink);
        evaluateSpace(ctx, sink);
        evaluateImbalance(ctx, sink);
        evaluateThreatMaps(ctx, sink);
        evaluateAdvancedThreats(ctx, sink);
        evaluateKingSafety(ctx, sink);
    }

}

#endif // VENGINE_EVAL_HCE_PIECEFEATURES_H
