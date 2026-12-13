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

#ifndef VENGINE_TIMEMANAGER_CONSTANTS_H
#define VENGINE_TIMEMANAGER_CONSTANTS_H

namespace VEngine {
#ifdef SPSA_TUNING
    inline double TM_CRISIS_MULT = 1.25379070687893;
    inline double TM_STABLE_MOVE_THRESHOLD = 0.5729665787294762;
    inline double TM_STABLE_EXTENSION = 1.8320806263395804;
    inline double TM_CLEAR_MOVE_THRESHOLD = 0.7286279404566759;
    inline double TM_EARLY_EXIT_REDUCTION = 0.7360103161094593;
    
    inline double TM_OPT_CONST_A = 0.007812751624269683;
    inline double TM_OPT_CONST_B = 0.0003323742403814948;
    inline double TM_OPT_MAX = 0.00408622327769288;
    inline double TM_MAX_CONST_A = 4.86574132520399;
    inline double TM_MAX_CONST_B = 4.533213183564056;
    inline double TM_MAX_MIN = 2.8907664804786504;
    inline double TM_PLY_WEIGHT_BASE = 0.8958919713685044;
    inline double TM_PLY_WEIGHT_MULT = 0.6104057620258171;
    inline double TM_PLY_WEIGHT_PEAK = 37.124141787583056;
    inline double TM_FALLING_EVAL_SCALE = 0.0025;
    inline double TM_FALLING_EVAL_MIN = 0.8;
    inline double TM_FALLING_EVAL_MAX = 1.6;
    inline double TM_MAX_FACTOR = 2.2;
    inline double TM_SOFT_CAP_FRACTION = 0.08;
    inline double TM_NEXT_ITER_FRACTION = 0.65;
#else
    constexpr double TM_CRISIS_MULT = 1.25379070687893;
    constexpr double TM_STABLE_MOVE_THRESHOLD = 0.5729665787294762;
    constexpr double TM_STABLE_EXTENSION = 1.8320806263395804;
    constexpr double TM_CLEAR_MOVE_THRESHOLD = 0.7286279404566759;
    constexpr double TM_EARLY_EXIT_REDUCTION = 0.7360103161094593;
    
    constexpr double TM_OPT_CONST_A = 0.007812751624269683;
    constexpr double TM_OPT_CONST_B = 0.0003323742403814948;
    constexpr double TM_OPT_MAX = 0.00408622327769288;
    constexpr double TM_MAX_CONST_A = 4.86574132520399;
    constexpr double TM_MAX_CONST_B = 4.533213183564056;
    constexpr double TM_MAX_MIN = 2.8907664804786504;
    constexpr double TM_PLY_WEIGHT_BASE = 0.8958919713685044;
    constexpr double TM_PLY_WEIGHT_MULT = 0.6104057620258171;
    constexpr double TM_PLY_WEIGHT_PEAK = 37.124141787583056;
    constexpr double TM_FALLING_EVAL_SCALE = 0.0025;   // per eval unit the score fell below its average
    constexpr double TM_FALLING_EVAL_MIN = 0.8;
    constexpr double TM_FALLING_EVAL_MAX = 1.6;
    constexpr double TM_MAX_FACTOR = 2.2;           // cap on node-share x instability x falling-eval
    constexpr double TM_SOFT_CAP_FRACTION = 0.08;   // soft time per move <= this share of the clock
    constexpr double TM_NEXT_ITER_FRACTION = 0.65;  // no new iteration after this share of the soft time
#endif
}

#endif // VENGINE_TIMEMANAGER_CONSTANTS_H
