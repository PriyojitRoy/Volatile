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

#ifndef VENGINE_TESTS_REGRESSION_SUPPORT_H
#define VENGINE_TESTS_REGRESSION_SUPPORT_H

#include "core/GameHistory.hpp"
#include "core/Board.hpp"
#include "core/Bitboard.hpp"
#include "core/MoveGen.hpp"
#include "search/Search.hpp"
#include "search/MovePicker.hpp"
#include "search/See.hpp"
#ifndef USE_NNUE
#include "eval/hce/PieceFeatures.hpp"
#endif
#include "search/TimeManager.hpp"
#include "search/TimeManagerConstants.hpp"
#include "search/Tablebase.hpp"
#ifndef USE_NNUE
#include "eval/hce/Evaluate.hpp"
#include "eval/hce/Endgame.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#endif
#include <iostream>
#include <set>
#include <random>
#include <vector>

using namespace VEngine;
inline int failures = 0;
static void check(bool ok, const char* name) {
    std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
    failures += !ok;
}
static uint64_t perft(Board& b, int depth) {

    if (!depth)
        return 1;
    MoveList list;
    MoveGen::generateAllMoves(b, list);
    uint64_t count = 0;
    for (int i = 0; i < list.size(); ++i) {
        Move m = list[i];
        if (!b.isLegalFast(m, b.getKingBlockers()[b.getSideToMove()] & b.getOccupancy()[b.getSideToMove()],
                           b.getCheckersBB()))
            continue;
        GameState st;
        b.makeMove(m, st);
        count += perft(b, depth - 1);
        b.unmakeMove(m);
    }
    return count;
}
#ifndef USE_NNUE
// White-minus-Black count with which `param` is emitted by the piece-feature visitors.
static int featureCount(Board& b, const int32_t& param) {
    EvalContext ctx = initContext(b);
    int total       = 0;
    auto sink       = [&](const int32_t& p, int color, int count) {
        if (&p == &param)
            total += color == White ? count : -count;
    };
    visitPieceFeatures(ctx, sink);
    return total;
}
#endif

void runEvaluationRegressions();
void runSearchRegressions(int argc, char** argv);
void runMoveGenerationRegressions();

#endif // VENGINE_TESTS_REGRESSION_SUPPORT_H
