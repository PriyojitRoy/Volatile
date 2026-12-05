#ifndef VENGINE_SEARCH_SEARCH_H
#define VENGINE_SEARCH_SEARCH_H

#include "common.h"
#include "search/HistoryTables.hpp"
#include <memory>
#include <functional>
#include <vector>
#include "core/Board.hpp"
#include "core/Move.hpp"
#include "core/MoveGen.hpp"
#include "search/TT.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

    struct Stack {
        Move currentMove;
        Move excludedMove;
        int staticEval = EVAL_NONE;
        int reduction = 0;
        int movedPieceIndex = 0;
        int capturedPieceIndex = 0;
    };

void updateLMRTable();
    struct SearchIteration {
        int depth;
        int score;
        int elapsed;
        uint64_t nodes;
        Move bestMove;
        std::vector<Move> pv;   // principal variation, starting with bestMove
    };

    // Triangular PV table: moves[ply] holds the best line found from that ply.
    struct PVTable {
        Move moves[MAX_PLY + 1][MAX_PLY + 1];
        int length[MAX_PLY + 1] = {};
    };

    class Search {
    public:
        std::unique_ptr<HistoryTables> tables = std::make_unique<HistoryTables>();
        std::unique_ptr<PVTable> pvTable = std::make_unique<PVTable>();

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
        int negamax(Board& board, int depth, int alpha, int beta, int ply, Stack* ss, bool isPV, bool cutNode = false);
        int quiescence(Board& board, int alpha, int beta, int ply, Stack* ss);

        uint64_t nodesSearched;
        int allocatedTime;
        std::vector<uint64_t> rootMoveNodes = std::vector<uint64_t>(65536, 0);
        uint64_t rootTotalNodes = 0;
        // Best fully-searched root move of the current iteration (set at ply 0).
        Move rootIterBest;
        int rootIterScore = 0;
        int rootDepth = 0;
        // Null move is disabled below this ply while a null-move verification search runs.
        int nmpMinPly = 0;
    };
}

#endif // VENGINE_SEARCH_SEARCH_H
