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

#ifndef VENGINE_EVAL_HCE_EVALUATOR_H
#define VENGINE_EVAL_HCE_EVALUATOR_H
#include <string>
#include <vector>
#include "core/Board.hpp"

namespace VEngine {
    
    class Evaluate {
    public:
        static int evaluate(const Board& board);
        static int lazyEvaluate(const Board& board);
        
#ifdef USE_NNUE
        // Compatibility with NNUE interface
        static bool load(const std::string& path);
        static const std::vector<float>& getBiases();
        static void computeLayer(float* input, float* weights, float* biases, float* output, int inSize, int outSize, bool activate);
#endif
    private:
        static void evaluatePawnStructure(const Board& board, int32_t& pawnMGDiff, int32_t& pawnEGDiff);
    };

    extern const int32_t game_phase_increment[6];

    #define S(mg, eg) ((int32_t)(((uint32_t)(uint16_t)(eg) << 16) | (uint16_t)(mg)))
    inline int32_t unpack_mg(int32_t s) { return (int16_t)(s & 0xFFFF); }
    inline int32_t unpack_eg(int32_t s) { return (int16_t)((s >> 16) & 0xFFFF); }
}

#endif // VENGINE_EVAL_HCE_EVALUATOR_H
