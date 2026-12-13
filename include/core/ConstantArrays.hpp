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

#ifndef VENGINE_CONSTANT_ARRAYS_H
#define VENGINE_CONSTANT_ARRAYS_H

#include "common.h"

namespace VEngine {
    class Bitboard;
    class OpeningBook;

    struct ConstantArrays {
        class BitboardData {
        private:
            friend class Bitboard;
            static const uint64_t rookMasks[64];
            static const int rookShifts[64];
            static const uint64_t rookMagics[64];
            
            static const uint64_t bishopMasks[64];
            static const int bishopShifts[64];
            static const uint64_t bishopMagics[64];
        };

        class PolyglotData {
        private:
            friend class OpeningBook;
            static const uint64_t PolyglotRandoms[781];
        };
    };
}

#endif // VENGINE_CONSTANT_ARRAYS_H
