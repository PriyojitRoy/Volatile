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

#ifndef VENGINE_UCI_UCIHANDLER_H
#define VENGINE_UCI_UCIHANDLER_H

#include <thread>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <sstream>
#include "core/Board.hpp"
#include "core/GameHistory.hpp"
#include "core/Move.hpp"

// Include the appropriate search backend
#include "search/Search.hpp"

namespace VEngine {

    struct Command {
        std::string syntax;
        std::string description;
        std::function<void(std::istringstream&)> handler;
    };

    class UCIHandler {
    public:
        UCIHandler();
        void loop();

        Move parseMove(const std::string& moveStr);
        GameHistory history;
        Board board;
        std::thread searchThread;
        bool isRunning;
        Search searcher;
        int moveOverhead = 50;   // ms
    private:
        std::unordered_map<std::string, Command> commands;
        void registerCommands();
    };
}

#endif // VENGINE_UCI_UCIHANDLER_H