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

#ifndef VENGINE_EVAL_NNUE_ACCUMULATOR_H
#define VENGINE_EVAL_NNUE_ACCUMULATOR_H

#include <array>
#include <vector>
#include <cstdint>

namespace VEngine {

    constexpr int NetworkHiddenSize = 256; 

    // Aligned to 64 bytes for optimal AVX2 / AVX-512 SIMD processing
    struct alignas(64) Accumulator {
        std::array<int16_t, NetworkHiddenSize> white;
        std::array<int16_t, NetworkHiddenSize> black;

        Accumulator();

        // TODO: Update parameters once Network.hpp defines the loaded weight structures
        void init(const std::vector<int16_t>& biases);
        
        // TODO: Implement incremental feature updates using SIMD (AVX2)
        // e.g. void addFeature(int featureIdx);
        // e.g. void removeFeature(int featureIdx);
        void updateSpecific(int index, int perspective, const int16_t* weights);
    };
}

#endif // VENGINE_EVAL_NNUE_ACCUMULATOR_H