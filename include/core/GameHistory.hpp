/*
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

#ifndef VENGINE_CORE_GAMEHISTORY_H
#define VENGINE_CORE_GAMEHISTORY_H

#include "common.h"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"

namespace VEngine {

class GameHistory {
public:
    void makeMove(Board& board, Move move) {
        if (board.state == &board.rootState)
            states.clear();

        states.emplace_back();
        board.makeMove(move, states.back());
    }

    GameHistory()                              = default;
    GameHistory(const GameHistory&)            = delete;
    GameHistory& operator=(const GameHistory&) = delete;

private:
    std::deque<GameState> states;
};

} // namespace VEngine

#endif // VENGINE_CORE_GAMEHISTORY_H
