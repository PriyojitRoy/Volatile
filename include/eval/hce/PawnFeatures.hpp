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

#ifndef VENGINE_EVAL_HCE_PAWNFEATURES_H
#define VENGINE_EVAL_HCE_PAWNFEATURES_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Constants.hpp"
#include "eval/hce/EvaluateConstants.hpp"

namespace VEngine {

enum class PawnFeature { Doubled, Passed, Isolated, Phalanx, Backward, Candidate, WeakUnopposed, WeakLever };

template<class Sink>
inline void visitPawnFeatures(const uint64_t (&pawns)[2], Sink&& sink) {
    for (int color = White; color <= Black; ++color) {
        uint64_t remaining = pawns[color];
        const uint64_t enemyPawnAttacks = Bitboard::getPawnAttacksBB(pawns[1 - color], 1 - color);

        while (remaining) {
            const int square = Bitboard::getLsb(remaining);
            Bitboard::popLsb(remaining);

            const int rank = square / 8;
            const int file = square % 8;
            const int tableSquare = color == White ? square ^ 56 : square;
            const uint64_t fileMask = 0x0101010101010101ULL << file;
            const uint64_t adjacent = ((fileMask << 1) & ~0x0101010101010101ULL)
                                    | ((fileMask >> 1) & ~0x8080808080808080ULL);
            const uint64_t forward = color == White
                ? (rank == 7 ? 0ULL : ~((1ULL << (8 * (rank + 1))) - 1))
                : (1ULL << (8 * rank)) - 1;

            if (pawns[color] & fileMask & forward)
                sink(PawnFeature::Doubled, file, color);   // same file index for both colours

            const bool passed = !(pawns[1 - color] & (fileMask | adjacent) & forward);
            if (passed)
                sink(PawnFeature::Passed, tableSquare, color);

            // Candidate passer: open file ahead, and at least as many own helpers (adjacent files,
            // level or behind) as enemy sentries (adjacent files, ahead).
            if (!passed && !(pawns[1 - color] & fileMask & forward)) {
                const uint64_t levelOrBehindMask = color == White
                    ? (1ULL << (8 * (rank + 1))) - 1
                    : ~((1ULL << (8 * rank)) - 1);
                const int helpers = Bitboard::countBits(pawns[color] & adjacent & levelOrBehindMask);
                const int sentries = Bitboard::countBits(pawns[1 - color] & adjacent & forward);
                if (helpers >= sentries)
                    sink(PawnFeature::Candidate, color == White ? rank : 7 - rank, color);
            }

            const bool isolated = !(pawns[color] & adjacent);
            if (isolated)
                sink(PawnFeature::Isolated, tableSquare, color);

            if (file != 0 && (pawns[color] & (1ULL << (square - 1))))
                sink(PawnFeature::Phalanx, color == White ? rank : 7 - rank, color);

            // Backward: not isolated, no neighbour level with or behind it, and the stop square
            // is attacked by an enemy pawn, so it cannot advance safely or be supported.
            const uint64_t levelOrBehind = color == White
                ? (1ULL << (8 * (rank + 1))) - 1
                : ~((1ULL << (8 * rank)) - 1);
            const int stop = color == White ? square + 8 : square - 8;
            const bool opposed = pawns[1 - color] & fileMask & forward;
            const bool backward = !isolated && !(pawns[color] & adjacent & levelOrBehind)
                                && stop >= 0 && stop < 64 && (enemyPawnAttacks & (1ULL << stop));
            if (backward)
                sink(PawnFeature::Backward, opposed ? 0 : 1, color);

            // A weak pawn on a file without enemy pawns is open to attack by rooks down that file.
            if ((isolated || backward) && !opposed)
                sink(PawnFeature::WeakUnopposed, 0, color);

            // A pawn attacked by two enemy pawns and defended by none will be lost or forced to trade.
            const uint64_t attackers = Bitboard::getPawnAttacks(square, color) & pawns[1 - color];
            const uint64_t defenders = Bitboard::getPawnAttacks(square, 1 - color) & pawns[color];
            if (Bitboard::countBits(attackers) == 2 && !defenders)
                sink(PawnFeature::WeakLever, 0, color);
        }
    }
}

template<class Sink>
inline void visitPawnScores(const uint64_t (&pawns)[2], Sink& sink) {
    visitPawnFeatures(pawns, [&](PawnFeature feature, int index, int color) {
        switch (feature) {
            case PawnFeature::Doubled: sink(doubled_pawn_penalty[index], color, 1); break;
            case PawnFeature::Passed: sink(passed_pawns[index], color, 1); break;
            case PawnFeature::Isolated: sink(isolated_pawns[index], color, 1); break;
            case PawnFeature::Phalanx: sink(phalanx_pawns[index], color, 1); break;
            case PawnFeature::Backward: sink(backward_pawns[index], color, 1); break;
            case PawnFeature::Candidate: sink(candidate_passers[index], color, 1); break;
            case PawnFeature::WeakUnopposed: sink(weak_unopposed_pawn, color, 1); break;
            case PawnFeature::WeakLever: sink(weak_lever, color, 1); break;
        }
    });
}

}

#endif // VENGINE_EVAL_HCE_PAWNFEATURES_H
