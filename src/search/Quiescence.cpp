#include "search/MovePicker.hpp"
#include "search/Search.hpp"
#include "search/CorrectionHistory.hpp"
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

        if (board.isInsufficientMaterial()) return 0;
        if (ply >= MAX_PLY - 1) return EvalBackend::evaluate(board);
        if (ply > 0 && (board.isSearchRepetition(ply) || board.getHalfMoveClock() >= 100)) return 0;
        nodesSearched++;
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
        if (cacheable && tt.probe(key, entry)) {
            ttMove = entry.move;
            int value = entry.value;
            if (value > SCORE_MATE_BOUND) value -= ply;
            if (value < -SCORE_MATE_BOUND) value += ply;
            if (entry.flag == TT_EXACT || (entry.flag == TT_LOWERBOUND && value >= beta)
                || (entry.flag == TT_UPPERBOUND && value <= alpha)) return value;
        }

        auto finish = [&](int value, TTNodeFlag flag) {
            if (cacheable && !stopSearch && (entry.key != key || entry.depth <= 0)) {
                int stored = value;
                if (value > SCORE_MATE_BOUND) stored += ply;
                if (value < -SCORE_MATE_BOUND) stored -= ply;
                tt.store(key, bestMove, stored, 0, flag);
            }
            return value;
        };

        int standPat = -INF;
        int bestScore = -INF;

        if (!inCheck) {
            int rawEval = EvalBackend::evaluate(board);

            CorrectionHistory correction(*tables, board);

            standPat = std::clamp(rawEval + correction.value(), -SCORE_MATE_BOUND, SCORE_MATE_BOUND);
            bestScore = standPat;

            if (standPat >= beta) return finish(standPat, TT_LOWERBOUND);
            if (alpha < standPat) alpha = standPat;

            if (standPat < alpha - QS_BIG_DELTA) return alpha;
        }

        int legalMoves = 0;

        MovePicker mp(*tables, board, ttMove, ply, ss, true, inCheck);
        Move m;
        uint64_t pinned = board.getKingBlockers()[board.getSideToMove()] & board.getOccupancy()[board.getSideToMove()];
        uint64_t checkers = board.getCheckersBB();

        while ((m = mp.nextMove()).getData() != 0) {
            if (m.getData() == ss->excludedMove.getData()) continue;
            if (!inCheck && m.getFlags() < FLAG_CAPTURE_MIN) continue;
            if (!inCheck && m.getFlags() >= FLAG_CAPTURE_MIN && !mp.seeAtLeast(QS_SEE_THRESHOLD)) continue;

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
