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

#ifndef VENGINE_EVAL_HCE_PAWNTABLE_H
#define VENGINE_EVAL_HCE_PAWNTABLE_H
#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <vector>

namespace VEngine {

    struct PawnEntry {
        uint64_t key;     
        int score;        
    };

    class PawnTable {
    private:
        std::vector<PawnEntry> table;
        uint64_t mask;

    public:
        PawnTable(size_t mbSize = 2) {
            size_t numEntries = (mbSize * 1024 * 1024) / sizeof(PawnEntry);
            
            size_t powerOf2 = 1ULL;
            while (powerOf2 <= numEntries) powerOf2 <<= 1ULL;
            powerOf2 >>= 1ULL;

            table.resize(powerOf2, {0, 0});
            mask = powerOf2 - 1;
        }

        void clear() {
            std::fill(table.begin(), table.end(), PawnEntry{0, 0});
        }

        bool probe(uint64_t key, int& outScore) const {
            const PawnEntry& entry = table[key & mask];
            if (entry.key == key) {
                outScore = entry.score;
                return true;
            }
            return false;
        }

        void store(uint64_t key, int score) {
            PawnEntry& entry = table[key & mask];
            entry.key = key;
            entry.score = score;
        }
    };

    // One pawn hash per thread (Lazy SMP); allocated on first use in each thread.
    extern thread_local PawnTable g_pawnTable;
}

#endif // VENGINE_EVAL_HCE_PAWNTABLE_H