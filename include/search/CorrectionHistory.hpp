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

#ifndef VENGINE_SEARCH_CORRECTIONHISTORY_H
#define VENGINE_SEARCH_CORRECTIONHISTORY_H

#include "common.h"
#include "core/Board.hpp"
#include "search/HistoryTables.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

class CorrectionHistory {
    constexpr static int Precision        = 256;
    constexpr static int LearningDivisor  = 64;
    constexpr static int MaxLearningDepth = 16;
    constexpr static int Tables           = 5;

    int* entries[Tables];
    int weights[Tables];
    int unused = 0; // stands in for the continuation entry when a previous move is missing

public:
    // `ss` is the node's stack entry: the continuation table is keyed by the last two moves.
    CorrectionHistory(HistoryTables& tables, const Board& board, const Stack* ss) {
        const int stm = board.getSideToMove();
        entries[0]    = &tables.pawnCorrHist[stm][board.getPawnKey() & 16383];
        entries[1]    = &tables.nonPawnCorrHist[stm][(board.getMinorKey() ^ board.getMajorKey()) & 16383];
        entries[2]    = &tables.minorCorrHist[stm][board.getMinorKey() & 16383];
        entries[3]    = &tables.majorCorrHist[stm][board.getMajorKey() & 16383];
        weights[0]    = CORR_WEIGHT_PAWN;
        weights[1]    = CORR_WEIGHT_NONPAWN;
        weights[2]    = CORR_WEIGHT_MINOR;
        weights[3]    = CORR_WEIGHT_MAJOR;

        const Move prev = (ss - 1)->currentMove, prev2 = (ss - 2)->currentMove;
        const bool known = prev.getData() != 0 && prev2.getData() != 0;
        entries[4]       = known ? &tables.contCorrHist[stm][(ss - 2)->movedPieceIndex][prev2.getTo()]
                                                 [(ss - 1)->movedPieceIndex][prev.getTo()]
                                 : &unused;
        weights[4]       = known ? CORR_WEIGHT_CONT : 0;
    }

    CorrectionHistory(const CorrectionHistory&)            = delete;
    CorrectionHistory& operator=(const CorrectionHistory&) = delete;

    int value() const {
        int64_t sum = 0;
        for (int i = 0; i < Tables; ++i)
            sum += int64_t(weights[i]) * *entries[i];
        return int(sum / (int64_t(std::max(1, CORR_EVAL_DIVISOR)) * Precision));
    }

    void update(int residual, int depth) {
        int64_t weightSquares = 0;
        for (int weight : weights)
            weightSquares += int64_t(weight) * weight;
        if (weightSquares == 0)
            return;

        const int error           = std::clamp(residual, -CORR_CLAMP_LIMIT, CORR_CLAMP_LIMIT);
        const int learningDepth   = std::clamp(depth, 0, MaxLearningDepth);
        const int64_t step        = int64_t(error) * learningDepth * std::max(1, CORR_EVAL_DIVISOR) * Precision;
        const int64_t denominator = LearningDivisor * weightSquares;
        const int64_t limit       = int64_t(CORR_HISTORY_DIVISOR) * Precision;

        for (int i = 0; i < Tables; ++i) {
            int64_t delta = step * weights[i] / denominator;
            // Gravity: decay toward zero so noisy residuals stay bounded
            // instead of random-walking to the clamp.
            delta -= int64_t(*entries[i]) * std::abs(delta) / limit;
            *entries[i] = int(std::clamp(int64_t(*entries[i]) + delta, -limit, limit));
        }
    }
};

} // namespace VEngine

#endif
