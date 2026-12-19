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

#include "search/Search.hpp"

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/MoveGen.hpp"
#include "search/MovePicker.hpp"
#include "search/OpeningBook.hpp"
#include "search/SearchConstants.hpp"
#include "search/TT.hpp"
#include "search/Tablebase.hpp"
#include "search/TimeManager.hpp"

namespace VEngine {

    Search::Search() : ownTT(64), tt(ownTT), stopSearch(false), isPondering(false), nodesSearched(0), allocatedTime(0) {
        prepareSearchTables();
    }

    Search::Search(TranspositionTable& sharedTT)
        : ownTT(1), tt(sharedTT), stopSearch(false), isPondering(false), nodesSearched(0), allocatedTime(0) {
        prepareSearchTables();
    }

    Search::~Search() {}

    void Search::setThreads(int count) {
        count = std::clamp(count, 1, 256);
        helpers.clear();
        for (int i = 1; i < count; ++i) helpers.push_back(std::make_unique<Search>(tt));
    }

    void Search::prepareSearchTables() {
        std::memset(tables->killers, 0, sizeof(tables->killers));
        std::memset(tables->history, 0, sizeof(tables->history));
        std::memset(tables->captureHistory, 0, sizeof(tables->captureHistory));
        std::memset(tables->contHistory, 0, sizeof(tables->contHistory));
        std::memset(tables->contHistory2, 0, sizeof(tables->contHistory2));
        std::memset(tables->pawnCorrHist, 0, sizeof(tables->pawnCorrHist));
        std::memset(tables->nonPawnCorrHist, 0, sizeof(tables->nonPawnCorrHist));
        std::memset(tables->minorCorrHist, 0, sizeof(tables->minorCorrHist));
        std::memset(tables->majorCorrHist, 0, sizeof(tables->majorCorrHist));
    }

    int Search::aspirationSearch(Board& board, int depth, int prevScore, Stack* ss) {
        std::fill(rootMoveNodes.begin(), rootMoveNodes.end(), 0);
        rootTotalNodes = 0;
        rootIterBest = Move();
        rootDepth = depth;
        nmpMinPly = 0;

        if (depth < ASPIRATION_MIN_DEPTH) return negamax(board, depth, -INF, INF, 0, ss, true);

        int delta = std::max(1, ASPIRATION_BASE + (depth * ASPIRATION_DEPTH_MULTIPLIER));
        int alpha = std::max(-INF, prevScore - delta);
        int beta = std::min(INF, prevScore + delta);
        int failCount = 0;
        int failHighs = 0;   // consecutive fail-highs; each re-search goes one ply shallower
        while (true) {
            const int score = negamax(board, std::max(1, depth - failHighs), alpha, beta, 0, ss, true);
            if (stopSearch) return score;

            // Widen from the score that fell outside the window, not from the old bound. After a
            // fail-low, beta moves down to the middle of the old window, which a fail-low shows
            // was too optimistic; after a fail-high the re-search can be shallower, since a move
            // that beat beta is likely to do so again.
            if (score <= alpha) {
                failCount++;
                beta = (alpha + beta) / 2;
                alpha = std::max(-INF, score - delta);
                failHighs = 0;
            } else if (score >= beta) {
                failCount++;
                beta = std::min(INF, score + delta);
                failHighs = std::min(failHighs + 1, ASPIRATION_FH_MAX_REDUCTION);
            } else {
                return score;
            }

            delta += delta / ASPIRATION_STEP_DIVISOR;
            if (failCount >= ASPIRATION_MAX_FAILS || delta > ASPIRATION_MAX_DELTA) {
                alpha = -INF;
                beta = INF;
            }
        }
    }

    // Helpers run without time control or output until the main thread sets stopSearch.
    // Odd helpers start one ply deeper so the threads do not search the same depths in lockstep.
    void Search::helperSearch(Board board, int maxDepth, int helperIndex) {
        std::fill(std::begin(stack), std::end(stack), Stack{});
        Stack* ss = stack + 2;
        std::memset(tables->killers, 0, sizeof(tables->killers));
        int prevScore = 0;
        for (int depth = 1 + (helperIndex & 1); depth <= maxDepth && !stopSearch; ++depth) {
            const int score = aspirationSearch(board, depth, prevScore, ss);
            if (stopSearch) break;
            prevScore = score;
        }
    }

    void Search::startHelpers(const Board& board, int maxDepth, std::vector<std::thread>& threads) {
        for (size_t i = 0; i < helpers.size(); ++i) {
            Search& helper = *helpers[i];
            helper.stopSearch = false;
            helper.isPondering = false;
            helper.maxNodesLimit = 0;
            helper.nodesSearched = 0;
            helper.publishedNodes = 0;
            helper.startTime = startTime;
            helper.allocatedTime = std::numeric_limits<int>::max();
            threads.emplace_back([&helper, root = board, maxDepth, i]() mutable {
                helper.helperSearch(root, maxDepth, static_cast<int>(i));
            });
        }
    }

    void Search::stopHelpers(std::vector<std::thread>& threads) {
        for (auto& helper : helpers) helper->stopSearch = true;
        for (auto& thread : threads) thread.join();
    }

    uint64_t Search::totalNodes() const {
        uint64_t total = nodesSearched;
        for (const auto& helper : helpers) total += helper->publishedNodes.load(std::memory_order_relaxed);
        return total;
    }

    // Counts legal root moves, stopping at two, and returns the first one in move-ordering order.
    // That move is the answer if the search is stopped before any root move raises alpha.
    static int countRootMoves(Board& board, Search& search, Stack* ss, Move& firstMove) {
        Move ttMove;
        TTEntry ttEntry;
        if (search.tt.probe(board.getZorbitKey(), ttEntry)) ttMove = ttEntry.move;

        MovePicker mp(*search.tables, board, ttMove, 0, ss, false, board.isCheck());
        const int stm = board.getSideToMove();
        const uint64_t pinned = board.getKingBlockers()[stm] & board.getOccupancy()[stm];
        const uint64_t checkers = board.getCheckersBB();

        int legalCount = 0;
        Move m;
        while (legalCount < 2 && (m = mp.nextMove()).getData() != 0) {
            if (!board.isLegalFast(m, pinned, checkers)) continue;
            if (legalCount++ == 0) firstMove = m;
        }
        return legalCount;
    }

    // An iteration can end without a root move raising alpha (e.g. every move failed low).
    // The TT move is then the best guess, but it may come from a hash collision, so it is
    // only trusted if it is a pseudo-legal move in this position.
    static bool isRootMove(Board& board, Move move) {
        MoveList moves;
        MoveGen::generateAllMoves(board, moves);
        for (int i = 0; i < moves.size(); i++)
            if (moves.moves[i].getData() == move.getData()) return true;
        return false;
    }

    Move Search::getBestMove(Board& board, int optimumTime, int maximumTime, int maxDepth) {
        Move bookMove = OpeningBook::getBookMove(board);
        if (bookMove.getData() != 0) return bookMove;

        const int totalPieces = Bitboard::countBits(board.getOccupancy()[Both]);
        if (Tablebase::isLoaded() && totalPieces <= Tablebase::MaxPieces) {
            int tbScore = 0;
            Move tbMove = Tablebase::probeRoot(board, tbScore);
            if (tbMove.getData() != 0) return tbMove;
        }

        tt.newSearch();
        TimeManager timeManager{optimumTime, maximumTime, optimumTime};

        std::fill(std::begin(stack), std::end(stack), Stack{});
        Stack* ss = stack + 2;

        Move bestMove;
        if (countRootMoves(board, *this, ss, bestMove) == 1) return bestMove;

        startTime = std::chrono::high_resolution_clock::now();
        allocatedTime = std::max(1, maximumTime - TIME_MARGIN_MS);
        stopSearch = false;
        nodesSearched = 0;

        std::memset(tables->killers, 0, sizeof(tables->killers));
        for (auto& side : tables->history)
            for (auto& from : side)
                for (int& entry : from) entry /= HISTORY_AGE_DIVISOR;

        Move prevBestMove;
        int prevScore = 0;
        int lastIterationEnd = 0;

        std::vector<std::thread> helperThreads;
        startHelpers(board, maxDepth, helperThreads);

        // The PV comes from the root PV table only when that line starts with `move`.
        auto report = [&](int depth, int score, Move move) {
            if (!onIteration) return;
            const int elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::high_resolution_clock::now() - startTime).count();
            std::vector<Move> pv;
            const PVTable& table = *pvTable;
            if (table.length[0] > 0 && table.moves[0][0] == move)
                pv.assign(table.moves[0], table.moves[0] + table.length[0]);
            else
                pv.push_back(move);
            onIteration({depth, selDepth, score, elapsed, totalNodes(), move, pv});
        };

        for (int depth = 1; depth <= maxDepth; depth++) {
            selDepth = 0;
            int score = aspirationSearch(board, depth, prevScore, ss);

            if (stopSearch) {
                // A root move that beat alpha in this unfinished iteration was
                // searched completely, so it is at least as good as the old best.
                if (rootIterBest.getData() != 0) bestMove = rootIterBest;
                else if (depth > 1) bestMove = prevBestMove;
                if (depth > 1) score = prevScore;
                // The last info line came from the previous iteration; report the move that
                // will actually be played so the final PV starts with the bestmove.
                if (rootIterBest.getData() != 0 && !(rootIterBest == prevBestMove))
                    report(depth, rootIterScore, rootIterBest);
                break;
            }

            TTEntry entry;
            if (rootIterBest.getData() != 0)
                bestMove = rootIterBest;
            else if (tt.probe(board.getZorbitKey(), entry) && entry.move.getData() != 0 && isRootMove(board, entry.move))
                bestMove = entry.move;

            const int elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::high_resolution_clock::now() - startTime).count();

            if (optimumTime != maximumTime)
                timeManager.update(depth, rootMoveNodes[bestMove.getData()], rootTotalNodes,
                                   depth > 1 && !(bestMove == prevBestMove), score);

            report(depth, score, bestMove);

            prevBestMove = bestMove;
            prevScore = score;
            if (std::abs(score) > SCORE_MATE_BOUND) break;

            if (!isPondering && timeManager.softLimitReached(elapsed)) break;

            // In clock games, do not start an iteration that cannot finish before the hard limit
            // (the next one usually takes at least twice as long as this one).
            const int iterationTime = elapsed - lastIterationEnd;
            lastIterationEnd = elapsed;
            if (!isPondering && optimumTime != maximumTime && elapsed + 2 * iterationTime > allocatedTime) break;
        }

        stopHelpers(helperThreads);

        lastEvalScore = prevScore;
        return bestMove;
    }
}
