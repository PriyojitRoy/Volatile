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

#include "common.h"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "uci/UCIHandler.hpp"
#include "uci/commands/Commands.hpp"

namespace VEngine {
    namespace Commands {
        void executePosition(UCIHandler& handler, std::istringstream& ss) {
            handler.searcher.stopSearch = true;
            if (handler.searchThread.joinable()) handler.searchThread.join();

            std::string token, type;
            if (!(ss >> type)) return;

            if (type == "startpos") {
                handler.board.reset(); 
                handler.board.parseFen(StartFen);
            } else if (type == "fen") {
                std::string fen;
                while (ss >> token && token != "moves") {
                    fen += token + " ";
                }
                handler.board.reset();
                handler.board.parseFen(fen);
            }

            if (token == "moves" || (ss >> token && token == "moves")) {
                std::string moveStr;
                while (ss >> moveStr) {
                    Move m = handler.parseMove(moveStr);
                    if (m.getData() != 0) { 
                        handler.history.makeMove(handler.board, m); 
                    }
                    else std::cout << "info string FATAL ERROR: Desync! Could not parse move: " << moveStr << std::endl;
                }
            }
        }
    }
}
