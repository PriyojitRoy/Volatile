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

#ifndef VENGINE_UCI_COMMANDS_HPP
#define VENGINE_UCI_COMMANDS_HPP

#include "common.h"

namespace VEngine {
    class UCIHandler;

    namespace Commands {
        void executeGo(UCIHandler& handler, std::istringstream& ss);
        void executePosition(UCIHandler& handler, std::istringstream& ss);
        void executePlay(UCIHandler& handler, std::istringstream& ss);
        void executeSetOption(UCIHandler& handler, std::istringstream& ss);
        void executePerft(UCIHandler& handler, std::istringstream& ss);
        void executeDivide(UCIHandler& handler, std::istringstream& ss);
        void executeMPerft(UCIHandler& handler, std::istringstream& ss);
        void executeMDivide(UCIHandler& handler, std::istringstream& ss);
        void executeSysinfo(UCIHandler& handler, std::istringstream& ss);
        void executeDisplay(UCIHandler& handler, std::istringstream& ss);
    }
}

#endif // VENGINE_UCI_COMMANDS_HPP
