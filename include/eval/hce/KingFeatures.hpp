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

#ifndef VENGINE_EVAL_HCE_KINGFEATURES_H
#define VENGINE_EVAL_HCE_KINGFEATURES_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/EvaluateConstants.hpp"

// King safety terms: the attack table, safe checks, weak squares, shelter and pawn storms.
namespace VEngine {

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

    // Rooks on a file through the enemy king's ring, and bishops whose diagonals reach it past
    // everything but pawns, that do not attack the ring yet: lines an attack can open.
    template<class Sink>
    inline void evaluateKingRingXrays(EvalContext& ctx, Sink& sink) {
        const uint64_t allPawns = ctx.pieces[White][Pawn] | ctx.pieces[Black][Pawn];
        for (int c = White; c <= Black; c++) {
            const uint64_t ring = ctx.kingInner[1 - c];
            int rooks = 0, bishops = 0;
            for (uint64_t b = ctx.pieces[c][Rook]; b; b &= b - 1) {
                const int sq = Bitboard::getLsb(b);
                rooks += (ring & (0x0101010101010101ULL << (sq % 8))) && !(Bitboard::getRookAttacks(sq, ctx.occ) & ring);
            }
            for (uint64_t b = ctx.pieces[c][Bishop]; b; b &= b - 1) {
                const int sq = Bitboard::getLsb(b);
                bishops += (Bitboard::getBishopAttacks(sq, allPawns) & ring) && !(Bitboard::getBishopAttacks(sq, ctx.occ) & ring);
            }
            if (rooks) sink(rook_on_king_ring, c, rooks);
            if (bishops) sink(bishop_on_king_ring, c, bishops);
        }
    }

}

#endif // VENGINE_EVAL_HCE_KINGFEATURES_H
