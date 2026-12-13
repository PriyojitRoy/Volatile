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
#include "search/SearchConstants.hpp"
#include "search/TimeManager.hpp"
#include "uci/UCIHandler.hpp"
#include "uci/commands/Commands.hpp"

namespace VEngine {
    namespace Commands {
        void executeGo(UCIHandler& handler, std::istringstream& ss) {
            TimeLimits limits;
            limits.moveOverhead = handler.moveOverhead;
            bool ponder = false;

            std::string token;
            while (ss >> token) {
                if (token == "wtime") ss >> limits.wtime;
                else if (token == "btime") ss >> limits.btime;
                else if (token == "winc") ss >> limits.winc;
                else if (token == "binc") ss >> limits.binc;
                else if (token == "movestogo") ss >> limits.movesToGo;
                else if (token == "movetime") ss >> limits.movetime;
                else if (token == "infinite") limits.infinite = true;
                else if (token == "depth") ss >> limits.depth;
                else if (token == "ponder") ponder = true;
            }

            TimeManager tm;
            int currentPly = (handler.board.getFullMoveNumber() - 1) * 2 + (handler.board.getSideToMove() == Black ? 1 : 0);
            tm.init(limits, handler.board.getSideToMove(), currentPly);

            int optTime = tm.optTime;
            int maxTime = tm.maxTime;

            handler.searcher.isPondering = ponder;

            if (handler.searchThread.joinable()) handler.searchThread.join();

            int maxDepth = limits.depth > 0 ? limits.depth : MAX_PLY;
            handler.searchThread = std::thread([&handler, optTime, maxTime, maxDepth]() {
                Move bestMove = handler.searcher.getBestMove(handler.board, optTime, maxTime, maxDepth);
                std::cout << "bestmove " << bestMove.toString() << std::endl;
            });
        }
    }
}
