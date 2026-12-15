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

#include "common.h"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "search/CorrectionHistory.hpp"
#include "search/MovePicker.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/TT.hpp"

#ifdef USE_NNUE
#include "eval/nnue/Network.hpp"
namespace VEngine { using EvalBackend = Network; }
#else
#include "eval/hce/Evaluate.hpp"
namespace VEngine { using EvalBackend = Evaluate; }
#endif
namespace VEngine {

    int Search::quiescence(Board& board, int alpha, int beta, int ply, Stack* ss) {
        pvTable->length[ply] = ply;   // the PV is not extended through quiescence

        if (board.isInsufficientMaterial()) return 0;
        if (ply >= MAX_PLY - 1) return EvalBackend::evaluate(board);
        if (ply > 0 && (board.isSearchRepetition(ply) || board.getHalfMoveClock() >= 100)) return 0;
        nodesSearched++;
        if (ply > selDepth) selDepth = ply;
        if (maxNodesLimit > 0 && nodesSearched >= maxNodesLimit)
            stopSearch = true;
        if (!isPondering && ((nodesSearched & NODE_POLLING_MASK) == 0)) {
            auto now = std::chrono::high_resolution_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count() >= allocatedTime) {
                stopSearch = true;
            }
        }
        if (stopSearch) return 0;

        bool inCheck = board.isCheck();

        const int originalAlpha = alpha;
        const bool cacheable = !ss->excludedMove.getData() && board.getHalfMoveClock() < 90;
        const auto key = board.getZorbitKey();
        TTEntry entry{};
        Move ttMove;
        Move bestMove;
        int rawEval = TT_NO_EVAL;   // stays unset in check
        const bool ttHit = cacheable && tt.probe(key, entry);
        if (ttHit) {
            ttMove = entry.move;
            int value = entry.value;
            value = scoreFromTT(value, ply);
            if (entry.flag == TT_EXACT || (entry.flag == TT_LOWERBOUND && value >= beta)
                || (entry.flag == TT_UPPERBOUND && value <= alpha)) return value;
        }

        auto finish = [&](int value, TTNodeFlag flag) {
            if (cacheable && !stopSearch && (entry.key != key || entry.depth <= 0)) {
                tt.store(key, bestMove, scoreToTT(value, ply), 0, flag, rawEval);
            }
            return value;
        };

        int standPat = -INF;
        int bestScore = -INF;

        if (!inCheck) {
            rawEval = ttHit && entry.eval != TT_NO_EVAL ? entry.eval : EvalBackend::evaluate(board);

            CorrectionHistory correction(*tables, board);

            standPat = std::clamp(fiftyMoveDamped(rawEval, board) + correction.value(),
                                  -SCORE_DECISIVE + 1, SCORE_DECISIVE - 1);
            bestScore = standPat;

            if (standPat >= beta) return finish(standPat, TT_LOWERBOUND);
            if (alpha < standPat) alpha = standPat;

        }

        // Delta pruning: skip a capture that cannot reach alpha even when it wins the captured
        // piece plus a margin. Checking captures and promotions are never skipped. (An earlier
        // version lost about 150 Elo: its margins were too small for the eval scale, and a
        // whole-node cut missed mating captures when far behind.)
        const bool deltaPrune = !inCheck && std::abs(alpha) < SCORE_MATE_BOUND;
        const uint64_t discoverers = deltaPrune ? board.discoveredCheckCandidates() : 0;
        int legalMoves = 0;

        MovePicker mp(*tables, board, ttMove, ply, ss, true, inCheck);
        Move m;
        uint64_t pinned = board.getKingBlockers()[board.getSideToMove()] & board.getOccupancy()[board.getSideToMove()];
        uint64_t checkers = board.getCheckersBB();

        while ((m = mp.nextMove()).getData() != 0) {
            if (m.getData() == ss->excludedMove.getData()) continue;
            if (!inCheck && m.getFlags() < FLAG_CAPTURE_MIN) continue;
            if (!inCheck && m.getFlags() >= FLAG_CAPTURE_MIN && !mp.seeAtLeast(QS_SEE_THRESHOLD)) continue;
            if (deltaPrune && !m.isPromotion()) {
                const int victim = m.isEnPassant() ? Pawn : board.getPieceAt(m.getTo());
                const int futility = standPat + QS_DELTA_MARGIN + QS_DELTA_VALUES[victim];
                if (futility <= alpha && board.isLegalFast(m, pinned, checkers) && !board.givesCheck(m, discoverers)) {
                    bestScore = std::max(bestScore, futility);
                    continue;
                }
            }

            if (!board.isLegalFast(m, pinned, checkers)) continue;
            GameState st;
            ss->movedPieceIndex = board.getPieceAt(m.getFrom());
            board.makeMove(m, st);
            legalMoves++;
            ss->currentMove = m;

            int score = -quiescence(board, -beta, -alpha, ply + 1, ss + 1);
            board.unmakeMove(m);
            if (stopSearch) return 0;

            if (score > bestScore) {
                bestScore = score;
                bestMove = m;
                if (score >= beta) return finish(score, TT_LOWERBOUND);
                if (score > alpha) alpha = score;
            }
        }

        if (inCheck && legalMoves == 0) return -MATE_SCORE + ply;

        return finish(bestScore, bestScore > originalAlpha ? TT_EXACT : TT_UPPERBOUND);
    }
}
