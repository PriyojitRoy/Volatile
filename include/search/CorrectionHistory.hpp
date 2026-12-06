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

#ifndef VENGINE_SEARCH_CORRECTIONHISTORY_H
#define VENGINE_SEARCH_CORRECTIONHISTORY_H

#include "core/Board.hpp"
#include "search/HistoryTables.hpp"
#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace VEngine {

class CorrectionHistory {
    constexpr static int Precision = 256;
    constexpr static int LearningDivisor = 64;
    constexpr static int MaxLearningDepth = 16;

    int& pawn;
    int& nonPawn;
    int& minor;
    int& major;

public:
    CorrectionHistory(HistoryTables& tables, const Board& board)
        : pawn(tables.pawnCorrHist[board.getSideToMove()][board.getPawnKey() & 16383]),
          nonPawn(tables.nonPawnCorrHist[board.getSideToMove()][(board.getMinorKey() ^ board.getMajorKey()) & 16383]),
          minor(tables.minorCorrHist[board.getSideToMove()][board.getMinorKey() & 16383]),
          major(tables.majorCorrHist[board.getSideToMove()][board.getMajorKey() & 16383]) {}

    int value() const {
        const int64_t sum = int64_t(CORR_WEIGHT_PAWN) * pawn
                          + int64_t(CORR_WEIGHT_NONPAWN) * nonPawn
                          + int64_t(CORR_WEIGHT_MINOR) * minor
                          + int64_t(CORR_WEIGHT_MAJOR) * major;

        return int(sum / (int64_t(std::max(1, CORR_EVAL_DIVISOR)) * Precision));
    }

    void update(int residual, int depth) {
        const int weights[] = {CORR_WEIGHT_PAWN, CORR_WEIGHT_NONPAWN,
                               CORR_WEIGHT_MINOR, CORR_WEIGHT_MAJOR};
        int* entries[] = {&pawn, &nonPawn, &minor, &major};

        int64_t weightSquares = 0;
        for (int weight : weights) weightSquares += int64_t(weight) * weight;
        if (weightSquares == 0) return;

        const int error = std::clamp(residual, -CORR_CLAMP_LIMIT, CORR_CLAMP_LIMIT);
        const int learningDepth = std::clamp(depth, 0, MaxLearningDepth);
        const int64_t step = int64_t(error) * learningDepth
                           * std::max(1, CORR_EVAL_DIVISOR) * Precision;
        const int64_t denominator = LearningDivisor * weightSquares;
        const int64_t limit = int64_t(CORR_HISTORY_DIVISOR) * Precision;

        for (int i = 0; i < 4; ++i) {
            int64_t delta = step * weights[i] / denominator;
            // Gravity: decay toward zero so noisy residuals stay bounded
            // instead of random-walking to the clamp.
            delta -= int64_t(*entries[i]) * std::abs(delta) / limit;
            *entries[i] = int(std::clamp(int64_t(*entries[i]) + delta, -limit, limit));
        }
    }
};

}

#endif
