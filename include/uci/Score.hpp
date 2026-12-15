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

#ifndef VENGINE_UCI_SCORE_H
#define VENGINE_UCI_SCORE_H

#include "common.h"
#include "search/TT.hpp"

namespace VEngine {

    // Eval units per 100 centipawns in UCI output. The HCE works in units about 3.66 times a
    // Stockfish centipawn (fitted against Stockfish 16 on 5301 quiet positions, where 100 cp
    // is close to a 50% chance of winning), so scores are divided down before they are shown.
    // Search and time management keep using the internal units.
#ifdef USE_NNUE
    constexpr int NORMALIZE_TO_PAWN = 100;
#else
    constexpr int NORMALIZE_TO_PAWN = 366;
#endif

    // An internal score as UCI centipawns. Tablebase results keep their value so they stay
    // recognisable; mate scores are reported as "score mate" before this is called.
    inline int toCentipawns(int score) {
        if (std::abs(score) >= SCORE_DECISIVE) return score;
        return static_cast<int>(std::lround(score * 100.0 / NORMALIZE_TO_PAWN));
    }
}

#endif // VENGINE_UCI_SCORE_H
