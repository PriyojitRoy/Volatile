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

#include "search/TimeManager.hpp"
#include "search/TimeManagerConstants.hpp"
#include "core/Constants.hpp"
#include <algorithm>
#include <cmath>

namespace VEngine {

    void TimeManager::init(const TimeLimits& limits, int sideToMove, int ply) {
        if (limits.infinite || limits.depth > 0) {
            optTime = maxTime = 2147483647;
            baseOpt = optTime;
            return;
        }

        if (limits.movetime > 0) {
            optTime = maxTime = limits.movetime;
            baseOpt = optTime;
            return;
        }

        double timeLeft = (sideToMove == White) ? (double)limits.wtime : (double)limits.btime;
        double increment = (sideToMove == White) ? (double)limits.winc : (double)limits.binc;

        if (timeLeft <= 0) {
            optTime = maxTime = 10;
            baseOpt = 10;
            return;
        }

        double pingOverhead = std::max(0, limits.moveOverhead);
        double engineFloor = 50.0; 
        
        if (timeLeft <= pingOverhead + 20.0) {
            optTime = maxTime = std::max(1, (int)timeLeft - (int)pingOverhead);
            baseOpt = optTime;
            return;
        }
        
        double safeTime = timeLeft - pingOverhead;
        double logTimeInSec = std::log10(std::max(1.0, safeTime) / 1000.0);
        
        double optConstant = TM_OPT_MAX * std::tanh(std::max(0.0, TM_OPT_CONST_A + TM_OPT_CONST_B * logTimeInSec) / TM_OPT_MAX);
        double maxConstant = std::max(TM_MAX_CONST_A + TM_MAX_CONST_B * logTimeInSec, TM_MAX_MIN);

        double plyWeight = TM_PLY_WEIGHT_BASE + TM_PLY_WEIGHT_MULT * std::exp(-std::pow(ply - TM_PLY_WEIGHT_PEAK, 2) / 1100.0);

        double optScale, maxScale;

        if (limits.movesToGo == 0) {
            optScale = std::min(0.012 + std::pow(ply + 2.5, 0.45) * optConstant, 0.18);
            maxScale = std::min(6.8, maxConstant + ply / 11.5);
        } else {
            optScale = (0.9 + ply / 105.0) / (double)limits.movesToGo;
            maxScale = 2.2 + (limits.movesToGo / 18.0);
        }

        double totalOpt = (safeTime * optScale * plyWeight) + (increment * 0.75);
        double totalMax = totalOpt * maxScale;

        double maxFraction = (increment > 0) ? 0.45 : 0.18;
        
        if (increment == 0 && safeTime < 12000) {
            maxFraction = 0.10; 
            totalOpt *= 0.8;    
        }

        int optCap = std::max(1, (int)(safeTime * 0.12));
        int maxCap = std::max(1, (int)(safeTime * maxFraction));
        optTime = std::clamp((int)totalOpt, std::min((int)engineFloor, optCap), optCap);
        maxTime = std::clamp((int)totalMax, std::min((int)engineFloor, maxCap), maxCap);

        if (maxTime < optTime) maxTime = optTime;
        baseOpt = optTime;
        softCap = std::max(baseOpt, (int)(safeTime * TM_SOFT_CAP_FRACTION));
    }

    void TimeManager::update(int currentDepth, uint64_t bestMoveNodes, uint64_t totalNodes, bool bestMoveChanged, int score) {
        optTime = std::clamp(baseOpt, 1, std::max(1, maxTime));

        // Track instability and the score trend on every iteration, even before adjusting.
        bestMoveChanges = bestMoveChanges * 0.5 + (bestMoveChanged ? 1.0 : 0.0);
        double falling = 1.0;
        if (haveScore)
            falling = std::clamp(1.0 + (scoreAverage - score) * TM_FALLING_EVAL_SCALE,
                                 TM_FALLING_EVAL_MIN, TM_FALLING_EVAL_MAX);
        scoreAverage = haveScore ? (scoreAverage + score) / 2.0 : score;
        haveScore = true;

        if (currentDepth < 6 || totalNodes == 0) return;

        double nodeFactor = 1.0;
        double nodeFraction = (double)std::min(bestMoveNodes, totalNodes) / totalNodes;
        if (nodeFraction > TM_CLEAR_MOVE_THRESHOLD && currentDepth > 10) nodeFactor = TM_EARLY_EXIT_REDUCTION;
        else if (nodeFraction < TM_STABLE_MOVE_THRESHOLD) nodeFactor = TM_STABLE_EXTENSION;

        const double instability = 1.0 + (TM_CRISIS_MULT - 1.0) * bestMoveChanges;
        const double factor = std::min(nodeFactor * instability * falling, TM_MAX_FACTOR);
        const double ceiling = std::max(1.0, (double)std::min(std::max(1, maxTime), softCap));
        optTime = (int)std::clamp(baseOpt * factor, 1.0, ceiling);
    }

    bool TimeManager::softLimitReached(int elapsedMs) const {
        return elapsedMs >= optTime;
    }

    bool TimeManager::hardLimitReached(int elapsedMs) const {
        return elapsedMs >= maxTime;
    }

}
