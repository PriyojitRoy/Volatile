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

#ifndef VENGINE_EVAL_NNUE_NETWORK_H
#define VENGINE_EVAL_NNUE_NETWORK_H

#include <string>
#include <vector>
#include "core/Board.hpp"
#include "eval/nnue/Accumulator.hpp"

namespace VEngine {
    
    class Network {
    public:
        // TODO: Implement the dense layer forward pass inside Network::evaluate() 
        // to collapse the 256-value accumulator into a single centipawn score.
        static int evaluate(const Board& board);
        static int lazyEvaluate(const Board& board);
        
        // TODO: Write the Network::load() function to actually read a .nnue binary file.
        static bool load(const std::string& path);
        static const std::vector<int16_t>& getBiases();

        // NNUE specific
        // TODO: Update layer computation to use int16_t/int8_t SIMD
        static void computeLayer(int16_t* input, int16_t* weights, int32_t* biases, int32_t* output, int inSize, int outSize, bool activate);
    }; 
}

#endif // VENGINE_EVAL_NNUE_NETWORK_H
