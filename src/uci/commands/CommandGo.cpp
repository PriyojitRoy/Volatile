#include "uci/commands/Commands.hpp"
#include "uci/UCIHandler.hpp"
#include "search/TimeManager.hpp"
#include "core/Constants.hpp"
#include <iostream>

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
