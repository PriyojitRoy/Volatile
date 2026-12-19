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

#ifndef VENGINE_SEARCH_SEARCH_H
#define VENGINE_SEARCH_SEARCH_H

#include "common.h"
#include "core/Board.hpp"
#include "core/Move.hpp"
#include "search/HistoryTables.hpp"
#include "search/SearchConstants.hpp"
#include "search/TT.hpp"

namespace VEngine {

    struct Stack {
        Move currentMove;
        Move excludedMove;
        int staticEval = EVAL_NONE;
        int reduction = 0;
        int movedPieceIndex = 0;
        int capturedPieceIndex = 0;
    };

    // Plies below the root that search code may read through ss - n; those entries stay empty.
    constexpr int STACK_OFFSET = 4;

void updateLMRTable();
    struct SearchIteration {
        int depth;
        int selDepth;   // deepest ply reached, quiescence included
        int score;
        int elapsed;
        uint64_t nodes;
        Move bestMove;
        std::vector<Move> pv;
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

    private:
        TranspositionTable ownTT;           // only used by a search that was not given a shared table
    public:
        TranspositionTable& tt;             // shared by all Lazy SMP threads
        std::function<void(const SearchIteration&)> onIteration;

        Search();
        explicit Search(TranspositionTable& sharedTT);
        ~Search();
        Search(const Search&) = delete;
        Search& operator=(const Search&) = delete;

        // Lazy SMP: `count` includes the main thread. Helpers share the TT but keep their own
        // histories; only the main thread manages time, reports and picks the move.
        // TODO: measure SMP scaling (all SPRTs so far are single-threaded); no thread voting yet.
        void setThreads(int count);
        int threadCount() const { return static_cast<int>(helpers.size()) + 1; }
        std::atomic<bool> stopSearch{false};
        std::atomic<bool> isPondering{false};
        Move getBestMove(Board& board, int optimumTime, int maximumTime, int maxDepth = MAX_PLY);
        std::chrono::time_point<std::chrono::high_resolution_clock> startTime;
        int lastEvalScore = 0;
        uint64_t maxNodesLimit = 0;

    public:
        int negamax(Board& board, int depth, int alpha, int beta, int ply, Stack* ss, bool isPV, bool cutNode = false);
        int quiescence(Board& board, int alpha, int beta, int ply, Stack* ss);
        // Static eval damped toward 0 as the 50-move counter grows (100% fresh, 50% at the limit).
        static int staticEvaluate(const Board& board);
        // The fifty-move damping staticEvaluate applies, for a raw eval obtained elsewhere.
        static int fiftyMoveDamped(int rawEval, const Board& board);

        uint64_t nodesSearched;
        // Copy of nodesSearched refreshed at every time poll, so the main thread can sum
        // node counts without racing on the plain counter.
        std::atomic<uint64_t> publishedNodes{0};
        int allocatedTime;
        std::vector<uint64_t> rootMoveNodes = std::vector<uint64_t>(65536, 0);
        uint64_t rootTotalNodes = 0;
        // Best root move of the current iteration whose search finished; still valid if the
        // iteration is stopped early.
        Move rootIterBest;
        int rootIterScore = 0;
        int rootDepth = 0;
        // Deepest ply any node of the current iteration reached (UCI "seldepth").
        int selDepth = 0;
        // Null move is disabled below this ply while a null-move verification search runs.
        int nmpMinPly = 0;

    private:
        int aspirationSearch(Board& board, int depth, int prevScore, Stack* ss);
        void helperSearch(Board board, int maxDepth, int helperIndex);
        void startHelpers(const Board& board, int maxDepth, std::vector<std::thread>& threads);
        void stopHelpers(std::vector<std::thread>& threads);
        uint64_t totalNodes() const;
        void prepareSearchTables();

        // Each returns the node's score when it cuts the node off, otherwise nothing.
        std::optional<int> nullMovePrune(Board& board, int depth, int beta, int eval, int ply,
                                         Stack* ss, bool improving, bool cutNode);
        std::optional<int> probCut(Board& board, int depth, int beta, int ply, Stack* ss,
                                   Move hashMove, bool cutNode);

        std::vector<std::unique_ptr<Search>> helpers;
    };
}

#endif // VENGINE_SEARCH_SEARCH_H
