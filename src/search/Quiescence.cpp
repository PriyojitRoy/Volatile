#include "search/MovePicker.hpp"
#include "search/Search.hpp"
#include "core/MoveGen.hpp"
#include "search/TT.hpp"
#include "core/Bitboard.hpp"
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
        if (ply > 0 && (board.isThreefoldRepetition() || board.getHalfMoveClock() >= 100)) return 0;
        nodesSearched++;
        if (maxNodesLimit > 0 && (uint64_t)nodesSearched >= maxNodesLimit)
            stopSearch = true;
        if (!isPondering && ((nodesSearched & NODE_POLLING_MASK) == 0)) {
            auto now = std::chrono::high_resolution_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count() >= allocatedTime) {
                stopSearch = true;
            }
        }
        if (stopSearch) return 0;

        bool inCheck = board.isCheck();

        int standPat = -INF;
        int bestScore = -INF;

        if (!inCheck) {
            int rawEval = EvalBackend::evaluate(board);

            int pawnK, nonPawnK, minorK, majorK;
            getCorrHistKeys(board, pawnK, nonPawnK, minorK, majorK);
            int stm = board.getSideToMove();
            int correction = CORR_WEIGHT_PAWN * tables->pawnCorrHist[stm][pawnK] +
                             CORR_WEIGHT_NONPAWN * tables->nonPawnCorrHist[stm][nonPawnK] +
                             CORR_WEIGHT_MINOR * tables->minorCorrHist[stm][minorK] +
                             CORR_WEIGHT_MAJOR * tables->majorCorrHist[stm][majorK];

            standPat = std::clamp(rawEval + correction / CORR_EVAL_DIVISOR, -SCORE_MATE_BOUND, SCORE_MATE_BOUND);
            bestScore = standPat;

            if (standPat >= beta) return beta;
            if (alpha < standPat) alpha = standPat;

            if (standPat < alpha - QS_BIG_DELTA) return alpha;
        }

        tt.prefetch(board.getZorbitKey());

        MoveList moves;
        int legalMoves = 0;

        Move ttMove;
        TTEntry ttEntry;
        if (tt.probe(board.getZorbitKey(), ttEntry)) {
            ttMove = ttEntry.move;
        }

        MovePicker mp(*tables, board, ttMove, ply, ss, true, inCheck);
        Move m;
        uint64_t pinned = board.getKingBlockers()[board.getSideToMove()] & board.getOccupancy()[board.getSideToMove()];
        uint64_t checkers = board.getCheckersBB();

        while ((m = mp.nextMove()).getData() != 0) {
            if (m.getData() == ss->excludedMove.getData()) continue;
            if (!inCheck && m.getFlags() < FLAG_CAPTURE_MIN) continue;
            if (!inCheck && m.getFlags() >= FLAG_CAPTURE_MIN && mp.seeScore() < QS_SEE_THRESHOLD) continue;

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
                if (score >= beta) return beta;
                if (score > alpha) alpha = score;
            }
        }

        if (inCheck && legalMoves == 0) return -MATE_SCORE + ply;

        return bestScore;
    }
}
