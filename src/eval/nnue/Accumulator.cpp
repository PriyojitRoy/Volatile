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

#include "eval/nnue/Accumulator.hpp"

#include "common.h"

namespace VEngine {
    Accumulator::Accumulator() {
        white.fill(0);
        black.fill(0);
    }
    
    void Accumulator::init(const std::vector<int16_t>& biases) {
         if (biases.size() < 256) return;
         std::memcpy(white.data(), biases.data(), 256 * sizeof(int16_t));
         std::memcpy(black.data(), biases.data(), 256 * sizeof(int16_t));
    }
    
    void Accumulator::updateSpecific(int index, int perspective, const int16_t* weights) {
        // TODO: Replace this scalar loop with _mm256_add_epi16 (AVX2) for extreme speed
        const int16_t* featureWeights = &weights[index * 256];    
        int16_t* target = (perspective == 0) ? white.data() : black.data();
        for (int i = 0; i < 256; i++) {
            target[i] += featureWeights[i];
        }
    }
}