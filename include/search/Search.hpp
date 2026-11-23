#ifndef VENGINE_SEARCH_SEARCH_H
#define VENGINE_SEARCH_SEARCH_H

#include "common.h"
#include "search/HistoryTables.hpp"
#include <memory>
#include <functional>
#include "core/Board.hpp"
#include "core/Move.hpp"
#include "core/MoveGen.hpp"
#include "search/TT.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

    struct Stack {
        Move currentMove;
        Move excludedMove;
        int staticEval = 0;
        int reduction = 0;
        int movedPieceIndex = 0;
        int capturedPieceIndex = 0;
    };

void getCorrHistKeys(const Board& board, int& pawnK, int& nonPawnK, int& minorK, int& majorK);

void updateLMRTable();
    struct SearchIteration {
        int depth;
        int score;
        int elapsed;
        int nodes;
        Move bestMove;
    };

    class Search {
    public:
        std::unique_ptr<HistoryTables> tables = std::make_unique<HistoryTables>();

        Stack stack[MAX_PLY + 10]{};

        TranspositionTable tt{64};
        std::function<void(const SearchIteration&)> onIteration;

        Search();
        ~Search();
        std::atomic<bool> stopSearch{false};
        std::atomic<bool> isPondering{false};
        Move getBestMove(Board& board, int optimumTime, int maximumTime, int maxDepth = MAX_PLY);
        std::chrono::time_point<std::chrono::high_resolution_clock> startTime;
        int lastEvalScore = 0;
        uint64_t maxNodesLimit = 0;

    public:
        int negamax(Board& board, int depth, int alpha, int beta, int ply, Stack* ss, bool isPV);
        int quiescence(Board& board, int alpha, int beta, int ply, Stack* ss);

        int nodesSearched;
        int allocatedTime;
        std::vector<uint64_t> rootMoveNodes = std::vector<uint64_t>(65536, 0);
        uint64_t rootTotalNodes = 0;
    };
}

#endif // VENGINE_SEARCH_SEARCH_H
