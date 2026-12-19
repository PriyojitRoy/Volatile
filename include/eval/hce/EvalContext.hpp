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

#ifndef VENGINE_EVAL_HCE_EVALCONTEXT_H
#define VENGINE_EVAL_HCE_EVALCONTEXT_H
#include "common.h"
#include "core/Board.hpp"

namespace VEngine {
    struct EvalContext {
        const Board& board;
        uint64_t occ;
        uint64_t pieces[2][6];
        uint64_t attacks[2][6];
        uint64_t allAttacks[2];
        uint64_t pawnAttacks[2];
        uint64_t mobilityArea[2];
        int kingSq[2];
        uint64_t kingInner[2];
        uint64_t kingOuter[2];
        uint64_t pinned[2] = {0, 0};
        uint64_t passed[2] = {0, 0};   // passed pawns, see passedPawns()
        // Gathered during mobility; indexed by the colour of the king being attacked.
        int kingAttackers[2] = {0, 0};
        int kingAttackUnits[2] = {0, 0};
        uint64_t kingPressure[2] = {0, 0};
        uint64_t attacked2[2] = {0, 0};   // squares attacked by at least two pieces of a colour
    };
}
#endif // VENGINE_EVAL_HCE_EVALCONTEXT_H
