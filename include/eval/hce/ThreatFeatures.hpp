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

#ifndef VENGINE_EVAL_HCE_THREATFEATURES_H
#define VENGINE_EVAL_HCE_THREATFEATURES_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/EvaluateConstants.hpp"

// Threat terms: attacked and hanging pieces, pawn-push threats. They read the attack maps
// that generateAttacksAndMobility fills.
namespace VEngine {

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

    // A queen with an enemy rook or bishop behind exactly one piece on its line: the queen is
    // pinned, or one move of that piece uncovers an attack on it.
    template<class Sink>
    inline void evaluateWeakQueen(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            const int them = 1 - c;
            for (uint64_t queens = ctx.pieces[c][Queen]; queens; queens &= queens - 1) {
                const int queen = Bitboard::getLsb(queens);
                uint64_t sliders = (Bitboard::getRookAttacks(queen, 0) & ctx.pieces[them][Rook])
                                 | (Bitboard::getBishopAttacks(queen, 0) & ctx.pieces[them][Bishop]);
                bool weak = false;
                for (; sliders && !weak; sliders &= sliders - 1)
                    weak = Bitboard::countBits(Bitboard::betweenBB[queen][Bitboard::getLsb(sliders)] & ctx.occ) == 1;
                if (weak) sink(weak_queen, c, 1);
            }
        }
    }

}

#endif // VENGINE_EVAL_HCE_THREATFEATURES_H
