#ifndef VENGINE_CORE_GAMEHISTORY_H
#define VENGINE_CORE_GAMEHISTORY_H

#include "core/Board.hpp"
#include <deque>

namespace VEngine {

class GameHistory {
public:
    void makeMove(Board& board, Move move) {
        if (board.state == &board.rootState) states.clear();

        states.emplace_back();
        board.makeMove(move, states.back());
    }

    GameHistory() = default;
    GameHistory(const GameHistory&) = delete;
    GameHistory& operator=(const GameHistory&) = delete;

private:
    std::deque<GameState> states;
};

}

#endif // VENGINE_CORE_GAMEHISTORY_H
