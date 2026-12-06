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

#ifndef VENGINE_TOOLS_BENCH_H
#define VENGINE_TOOLS_BENCH_H

#include <cstdint>
#include <ostream>

namespace VEngine::Bench {

    constexpr int DEFAULT_DEPTH = 13;

    // Searches a fixed set of positions to `depth` on one thread, each with a fresh search,
    // and returns the total node count. The count is a fingerprint of the search behaviour:
    // any change that alters it changes how the engine plays. OpenBench runs "Volatile bench"
    // and reads the last "<nodes> nodes <nps> nps" line, so keep that output format.
    // NOTE: changing the positions or DEFAULT_DEPTH changes every bench number; do it only in a
    // commit of its own and update the reference nps on the OpenBench server.
    uint64_t run(int depth, std::ostream& out);
}

#endif // VENGINE_TOOLS_BENCH_H
