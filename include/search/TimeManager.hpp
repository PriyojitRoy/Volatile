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

#ifndef VENGINE_SEARCH_TIMEMANAGER_H
#define VENGINE_SEARCH_TIMEMANAGER_H
#include <cstdint>
#include <limits>

namespace VEngine {
    struct TimeLimits {
        bool infinite = false;
        int depth = 0;
        int movetime = 0;
        int wtime = 0;
        int btime = 0;
        int winc = 0;
        int binc = 0;
        int movesToGo = 0;
        int moveOverhead = 50;   // ms
    };

    class TimeManager {
    public:
        int optTime;
        int maxTime;
        int baseOpt;
        int softCap = std::numeric_limits<int>::max();   // clock-based ceiling for the adjusted optTime
        double bestMoveChanges = 0;   // decays by half per iteration, +1 on a change
        double scoreAverage = 0;
        bool haveScore = false;

        void init(const TimeLimits& limits, int sideToMove, int ply = 30);
        void update(int currentDepth, uint64_t bestMoveNodes, uint64_t totalNodes, bool bestMoveChanged, int score);
        bool softLimitReached(int elapsedMs) const;
        bool hardLimitReached(int elapsedMs) const;
    };
}
#endif // VENGINE_SEARCH_TIMEMANAGER_H
