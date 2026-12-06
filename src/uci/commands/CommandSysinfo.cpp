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

#include "uci/commands/Commands.hpp"
#include "uci/UCIHandler.hpp"
#include <iostream>

namespace VEngine {
    namespace Commands {
        void executeSysinfo(UCIHandler& /*handler*/, std::istringstream& /*ss*/) {
            std::cout << "info string Compiler: " << __VERSION__ << std::endl;
            std::cout << "info string Architecture: " << (sizeof(void*) == 8 ? "64-bit" : "32-bit") << std::endl;
#ifdef __AVX2__
            std::cout << "info string AVX2: Yes" << std::endl;
#else
            std::cout << "info string AVX2: No" << std::endl;
#endif
#ifdef __BMI2__
            std::cout << "info string BMI2: Yes" << std::endl;
#else
            std::cout << "info string BMI2: No" << std::endl;
#endif
#ifdef __POPCNT__
            std::cout << "info string POPCNT: Yes" << std::endl;
#else
            std::cout << "info string POPCNT: No" << std::endl;
#endif
#ifdef USE_NNUE
            std::cout << "info string Eval: NNUE" << std::endl;
#else
            std::cout << "info string Eval: HCE" << std::endl;
#endif
        }
    }
}
