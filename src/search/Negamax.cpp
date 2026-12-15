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
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "search/CorrectionHistory.hpp"
#include "search/MovePicker.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/TT.hpp"
#include "search/Tablebase.hpp"

#ifdef USE_NNUE
#include "eval/nnue/Network.hpp"
namespace VEngine { using EvalBackend = Network; }
#else
#include "eval/hce/Evaluate.hpp"
namespace VEngine { using EvalBackend = Evaluate; }
#endif

namespace VEngine {

    static double LMRTable[MAX_PLY][MAX_PLY];

    // Also called when the tuner changes c1/c2 through setoption.
    void updateLMRTable() {
        for (int depth = 1; depth < MAX_PLY; depth++)
            for (int moves = 1; moves < MAX_PLY; moves++)
                LMRTable[depth][moves] = c1 + std::log(depth) * std::log(moves) / std::max(0.001, (double)c2);
    }

    [[maybe_unused]] static const bool lmrTableReady = (updateLMRTable(), true);

    // History gravity: the bonus shrinks as the entry approaches +-HISTORY_MAX_BONUS.
    static void updateHistory(int& entry, int bonus) {
        entry += bonus - entry * std::abs(bonus) / HISTORY_MAX_BONUS;
    }

    static bool isKiller(const HistoryTables& t, int ply, Move m) {
        return t.killers[ply][0] == m || t.killers[ply][1] == m;
    }

    // Butterfly history plus both continuation histories, as used for quiet-move pruning and LMR.
    static int quietHistoryScore(const HistoryTables& t, int stm, Move m, const Stack* ss) {
        int score = t.quietEntry(stm, ss->threats.all, m);
        const Move prev = (ss - 1)->currentMove;
        if (prev.getData() != 0)
            score += t.contHistory[stm][(ss - 1)->movedPieceIndex][prev.getTo()][ss->movedPieceIndex][m.getTo()];
        const Move ownPrev = (ss - 2)->currentMove;
        if (ownPrev.getData() != 0)
            score += t.contHistory2[stm][(ss - 2)->movedPieceIndex][ownPrev.getTo()][ss->movedPieceIndex][m.getTo()];
        return score;
    }

    // Adds `bonus` to the continuation-history entries of a quiet move made by `piece`.
    static void updateContinuations(HistoryTables& t, int stm, const Stack* ss, int piece, Move m, int bonus) {
        const Move prev = (ss - 1)->currentMove;
        if (prev.getData() != 0)
            updateHistory(t.contHistory[stm][(ss - 1)->movedPieceIndex][prev.getTo()][piece][m.getTo()], bonus);
        const Move ownPrev = (ss - 2)->currentMove;
        if (ownPrev.getData() != 0)
            updateHistory(t.contHistory2[stm][(ss - 2)->movedPieceIndex][ownPrev.getTo()][piece][m.getTo()], bonus);
    }

    // Beta cutoff by `best`: reward it and penalise the moves of the same kind searched before it.
    // The bonus is applied before the penalties on purpose: two quiets of the same piece type to
    // the same square share continuation entries, so the order changes the result.
    static void updateCutoffHistories(HistoryTables& t, const Board& board, const Stack* ss, int ply, int depth,
                                      Move best, const Move* quiets, int quietCount,
                                      const uint16_t* captures, int captureCount) {
        const int cappedDepth = std::min(depth, HISTORY_BONUS_MAX_DEPTH);
        const int bonus = cappedDepth * cappedDepth * HISTORY_BONUS_MULT;
        const int stm = board.getSideToMove();

        if (best.getFlags() < FLAG_CAPTURE_MIN) {
            t.killers[ply][1] = t.killers[ply][0];
            t.killers[ply][0] = best;

            updateHistory(t.quietEntry(stm, ss->threats.all, best), bonus);
            updateContinuations(t, stm, ss, ss->movedPieceIndex, best, bonus);

            for (int i = 0; i < quietCount; i++) {
                const Move quiet = quiets[i];
                if (quiet.getData() == best.getData()) continue;
                updateHistory(t.quietEntry(stm, ss->threats.all, quiet), -bonus);
                updateContinuations(t, stm, ss, board.getPieceAt(quiet.getFrom()), quiet, -bonus);
            }

            if (ply > 0 && t.plyMoves[ply - 1].getData() != 0) {
                const int prevPiece = board.getPieceAt(t.plyMoves[ply - 1].getTo());
                if (prevPiece != None) t.counterMoves[prevPiece][t.plyMoves[ply - 1].getTo()] = best;
            }
        }

        int* cutoffCapture = best.isCapture() ? &t.captureEntry(board, best) : nullptr;
        if (cutoffCapture) updateHistory(*cutoffCapture, bonus);

        for (int i = 0; i < captureCount; ++i) {
            int& entry = t.captureEntry(board, Move(captures[i]));
            if (&entry != cutoffCapture) updateHistory(entry, -bonus);
        }
    }

    struct LmrContext {
        int depth, legalMoves, ply, histScore;
        bool isQuiet, isBadCapture, isPV, improving, cutNode, createsThreat;
    };

    // After a quiet move by `us`: whether the moved piece, now on `to`, attacks an enemy
    // piece worth more than itself (a pawn hitting a piece, a minor hitting a rook or queen,
    // a rook hitting a queen).
    static bool attacksBiggerPiece(const Board& board, int piece, int to, int us) {
        const int them = us ^ 1;
        const uint64_t occ = board.getOccupancy()[Both];
        const uint64_t majors = board.getPieces(Rook, them) | board.getPieces(Queen, them);
        switch (piece) {
            case Pawn:
                return Bitboard::getPawnAttacks(to, us)
                       & (majors | board.getPieces(Knight, them) | board.getPieces(Bishop, them));
            case Knight: return Bitboard::getKnightAttacks(to) & majors;
            case Bishop: return Bitboard::getBishopAttacks(to, occ) & majors;
            case Rook: return Bitboard::getRookAttacks(to, occ) & board.getPieces(Queen, them);
            default: return false;
        }
    }

    static int lateMoveReduction(const HistoryTables& t, const Stack* ss, Move m, const LmrContext& c) {
        int reduction = (int)LMRTable[c.depth][std::min(c.legalMoves, LMR_MAX_MOVES_CALC)];

        if (c.isQuiet) reduction -= c.histScore / LMR_HISTORY_DIVISOR;
        if (c.isPV) reduction += LMR_PV_REDUCT;
        if (!c.improving) reduction += LMR_NON_IMPROVING_REDUCT;
        if (c.cutNode) reduction += LMR_CUTNODE_REDUCT;
        if (t.failHighCount[c.ply + 1] >= LMR_FAIL_HIGH_MIN) reduction += LMR_FAIL_HIGH_REDUCT;
        if (isKiller(t, c.ply, m)) reduction += LMR_KILLER_REDUCT;
        if (c.createsThreat) reduction -= LMR_THREAT_REDUCT;

        if (c.isBadCapture) {
            const int attacker = ss->movedPieceIndex;
            const int victim = ss->capturedPieceIndex;
            if (attacker != None && victim != None) {
                const int captureHist = t.captureHistory[attacker][victim][m.getTo()];
                if (captureHist < 0) reduction += LMR_BAD_CAPTURE_HIST_REDUCT;
                else if (captureHist > GREAT_HISTORY_SCORE) reduction += LMR_GOOD_CAPTURE_HIST_REDUCT;
            }
            reduction += LMR_BAD_CAPTURE_REDUCT;
        }

        // Never reduce below a 1-ply search.
        return std::clamp(reduction, 0, std::max(0, c.depth - 2));
    }

    static void updatePV(PVTable& pv, int ply, Move m) {
        pv.moves[ply][ply] = m;
        const int childLength = std::max(pv.length[ply + 1], ply + 1);
        for (int i = ply + 1; i < childLength; ++i) pv.moves[ply][i] = pv.moves[ply + 1][i];
        pv.length[ply] = childLength;
    }

    static bool hasNonPawnMaterial(const Board& board) {
        return board.getOccupancy()[board.getSideToMove()]
             & ~(board.getPieces(Pawn, Both) | board.getPieces(King, Both));
    }

    int Search::fiftyMoveDamped(int rawEval, const Board& board) {
        const int halfMoves = std::min(board.getHalfMoveClock(), 100);
        return rawEval * (200 - halfMoves) / 200;
    }

    int Search::staticEvaluate(const Board& board) {
        return fiftyMoveDamped(EvalBackend::evaluate(board), board);
    }

    std::optional<int> Search::nullMovePrune(Board& board, int depth, int beta, int eval, int ply,
                                             Stack* ss, bool improving, bool cutNode) {
        GameState nullState;
        board.makeNullMove(nullState);
        ss->currentMove = Move();

        int R = NMP_BASE_REDUCTION + depth / NMP_DEPTH_DIVISOR + std::min(3, (eval - beta) / std::max(1, NMP_EVAL_DIVISOR));
        if (!improving) R--;
        if (eval - beta > NMP_BASE_MARGIN + (depth * NMP_DEPTH_MULTIPLIER)) R++;

        const int nullDepth = std::max(1, depth - R - 1);
        int nullScore = -negamax(board, nullDepth, -beta, -beta + 1, ply + 1, ss + 1, false, !cutNode);
        board.unmakeNullMove();
        if (stopSearch) return 0;
        if (nullScore < beta) return std::nullopt;

        if (nullScore >= SCORE_MATE_BOUND) nullScore = beta;
        if (nmpMinPly || depth < NMP_VERIFY_DEPTH) return nullScore;

        // Verification at high depth guards against zugzwang: re-search this node
        // without the null move, with null move disabled for the next plies.
        nmpMinPly = ply + 3 * nullDepth / 4;
        const int verified = negamax(board, nullDepth, beta - 1, beta, ply, ss, false, false);
        nmpMinPly = 0;
        if (stopSearch) return 0;
        if (verified >= beta) return nullScore;
        return std::nullopt;
    }

    // A good capture that beats beta by a margin in a reduced search is taken as a cutoff.
    std::optional<int> Search::probCut(Board& board, int depth, int beta, int ply, Stack* ss,
                                       Move hashMove, bool cutNode) {
        const int probBeta = beta + PROBCUT_BASE_MARGIN + (depth * PROBCUT_DEPTH_MULTIPLIER);
        MovePicker captures(*tables, board, hashMove, ply, ss, true, false);
        const int stm = board.getSideToMove();
        const uint64_t pinned = board.getKingBlockers()[stm] & board.getOccupancy()[stm];
        Move capture;
        while ((capture = captures.nextMove()).getData()) {
            if (!capture.isCapture() || !board.isLegalFast(capture, pinned, 0)) continue;
            if (!captures.seeAtLeast(0)) continue;

            ss->currentMove = capture;
            ss->movedPieceIndex = board.getPieceAt(capture.getFrom());
            GameState state;
            board.makeMove(capture, state);
            int score = -quiescence(board, -probBeta, 1 - probBeta, ply + 1, ss + 1);
            if (score >= probBeta && !stopSearch)
                score = -negamax(board, depth - PROBCUT_REDUCTION - 1, -probBeta,
                                 1 - probBeta, ply + 1, ss + 1, false, !cutNode);
            board.unmakeMove(capture);
            if (stopSearch) return 0;
            if (score >= probBeta) return score;
        }
        return std::nullopt;
    }

    int Search::negamax(Board& board, int depth, int alpha, int beta, int ply, Stack* ss, bool isPV, bool cutNode) {
        pvTable->length[ply] = ply;

        if (board.isInsufficientMaterial()) return 0;
        if (ply >= MAX_PLY - 1) return EvalBackend::evaluate(board);

        depth = std::min(depth, MAX_PLY - 1);
        const bool excludedSearch = ss->excludedMove.getData() != 0;
        const int originalAlpha = alpha;

        nodesSearched++;
        if (ply > selDepth) selDepth = ply;
        tt.prefetch(board.getZorbitKey());

        if (maxNodesLimit > 0 && nodesSearched >= maxNodesLimit) {
            stopSearch = true;
            return alpha;
        }
        if ((nodesSearched & NODE_POLLING_MASK) == 0) {
            publishedNodes.store(nodesSearched, std::memory_order_relaxed);
            if (!isPondering) {
                auto now = std::chrono::high_resolution_clock::now();
                if (std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count() >= allocatedTime)
                    stopSearch = true;
            }
        }
        if (stopSearch) return 0;

        if (ply > 0 && (board.isSearchRepetition(ply) || board.getHalfMoveClock() >= 100)) return 0;

        // Mate distance pruning.
        const int mateValue = MATE_SCORE - ply;
        if (alpha < -mateValue) alpha = -mateValue;
        if (beta > mateValue - 1) beta = mateValue - 1;
        if (alpha >= beta) return alpha;

        if (ply < MAX_PLY) tables->failHighCount[ply + 1] = 0;

        TTEntry ttEntry{};
        Move hashMove;
        const bool ttHit = tt.probe(board.getZorbitKey(), ttEntry);
        int ttValue = ttEntry.value;

        if (ttHit) {
            hashMove = ttEntry.move;
            ttValue = scoreFromTT(ttValue, ply);

            if (ttEntry.depth >= depth && ply > 0 && !isPV && !excludedSearch) {
                if (ttEntry.flag == TT_EXACT) return ttValue;
                if (ttEntry.flag == TT_LOWERBOUND) alpha = std::max(alpha, ttValue);
                if (ttEntry.flag == TT_UPPERBOUND) beta = std::min(beta, ttValue);
                if (alpha >= beta) return ttValue;
            }
        }

        // Tablebase probe after the TT check, so stored WDL results avoid repeated probes.
        const int totalPieces = Bitboard::countBits(board.getOccupancy()[Both]);
        if (Tablebase::isLoaded() && totalPieces <= Tablebase::MaxPieces) {
            int tbScore;
            if (Tablebase::probeWDL(board, tbScore)) {
                const int value = tbScore > 0 ? TB_WIN_SCORE - ply : tbScore < 0 ? -TB_WIN_SCORE + ply : 0;
                const TTNodeFlag bound = tbScore > 0 ? TT_LOWERBOUND : tbScore < 0 ? TT_UPPERBOUND : TT_EXACT;
                // A WDL result is exact for any depth, so store it deep to avoid re-probing.
                if (!excludedSearch)
                    tt.store(board.getZorbitKey(), Move(), scoreToTT(value, ply),
                             std::min(MAX_PLY - 1, depth + 6), bound);
                return value;
            }
        }

        // Internal iterative reduction: without a hash move this node is likely poorly
        // ordered, so search it one ply shallower instead of running a separate IID search.
        if (!excludedSearch && depth >= IIR_MIN_DEPTH && hashMove.getData() == 0) depth--;

        if (depth <= 0) return quiescence(board, alpha, beta, ply, ss);

        CorrectionHistory correction(*tables, board);

        const bool inCheck = board.isCheck();

        // The raw eval comes from the TT when an earlier visit stored it; in check it is not used.
        // Static evals stay below the decisive range so they are never mistaken for mate or
        // tablebase scores (which the TT stores relative to the node).
        const int rawEval = inCheck ? TT_NO_EVAL
                          : ttHit && ttEntry.eval != TT_NO_EVAL ? ttEntry.eval : EvalBackend::evaluate(board);
        const int staticEval = inCheck ? 0
                             : std::clamp(fiftyMoveDamped(rawEval, board) + correction.value(),
                                          -SCORE_DECISIVE + 1, SCORE_DECISIVE - 1);

        // In check the static eval is meaningless, so later plies must not compare against it.
        ss->staticEval = inCheck ? EVAL_NONE : staticEval;

        // Plies 0-1 read the stack sentinels, which hold EVAL_NONE (unknown).
        const int prevStaticEval = (ss - 2)->staticEval;
        const bool improving = !inCheck && (prevStaticEval == EVAL_NONE || staticEval >= prevStaticEval);

        // A TT bound on the right side of the static eval is a better estimate than the eval.
        int eval = staticEval;
        if (ttHit && !inCheck && std::abs(ttValue) < SCORE_MATE_BOUND
            && ttEntry.flag != (ttValue > staticEval ? TT_UPPERBOUND : TT_LOWERBOUND))
            eval = ttValue;

        const bool canPrune = !excludedSearch && !isPV && !inCheck;

        if (canPrune && depth <= RAZOR_MIN_DEPTH && std::abs(alpha) < SCORE_MATE_BOUND
            && eval + RAZOR_BASE_MARGIN + (RAZOR_DEPTH_MULTIPLIER * depth * depth) <= alpha) {
            const int qsScore = quiescence(board, alpha, beta, ply, ss);
            if (qsScore <= alpha) return qsScore;
        }

        if (canPrune && depth <= RFP_MIN_DEPTH && std::abs(beta) < SCORE_MATE_BOUND) {
            int rfpMargin = improving
                ? (RFP_BASE_MARGIN / 2) + (RFP_DEPTH_MULTIPLIER * (depth - 1))
                : RFP_BASE_MARGIN + (RFP_DEPTH_MULTIPLIER * depth);
            rfpMargin += (depth * depth * 2);
            if (eval - rfpMargin >= beta) return (eval + beta) / 2;
        }

        if (canPrune && (ss - 1)->currentMove.getData() != 0 && hasNonPawnMaterial(board)
            && depth >= std::max(3, NMP_MIN_DEPTH) && ply > 0 && ply >= nmpMinPly && eval >= beta) {
            if (auto score = nullMovePrune(board, depth, beta, eval, ply, ss, improving, cutNode)) return *score;
        }

        if (canPrune && depth >= PROBCUT_MIN_DEPTH && depth > PROBCUT_REDUCTION && std::abs(beta) < SCORE_MATE_BOUND) {
            if (auto score = probCut(board, depth, beta, ply, ss, hashMove, cutNode)) return *score;
        }

        // Singular extensions run in PV and non-PV nodes (not the root). The ply cap keeps
        // repeated extensions from growing the tree without bound.
        int seExtension = 0;
        const bool trySingular = ply > 0 && ply < 2 * rootDepth && depth >= SE_MIN_DEPTH
                                 && ttHit && hashMove.getData() != 0
                                 && ttEntry.depth >= depth - SE_TT_DEPTH_MARGIN
                                 && ttEntry.flag != TT_UPPERBOUND
                                 && !excludedSearch
                                 && std::abs(ttValue) < SCORE_MATE_BOUND;

        if (trySingular) {
            const int singularBeta = std::max(-MATE_SCORE, ttValue - depth);
            const int singularDepth = (depth - 1) / 2;

            ss->excludedMove = hashMove;
            const int seScore = negamax(board, singularDepth, singularBeta - 1, singularBeta, ply, ss, false, cutNode);
            ss->excludedMove = Move();
            if (stopSearch) return 0;

            if (seScore < singularBeta) {
                seExtension = 1;
                if (!isPV && seScore < singularBeta - (SE_BASE_MARGIN + depth * SE_DEPTH_MULTIPLIER))
                    seExtension = 2;
            } else if (seScore >= beta) {
                // Multi-cut: another move also beats beta without the hash move.
                return seScore;
            } else if (ttValue >= beta) {
                seExtension = -2;
            }
        }

        const int stm = board.getSideToMove();
        int legalMoves = 0;
        int bestScore = -INF;
        Move bestMove;
        Move quietsSearched[256];
        int quietCount = 0;
        uint16_t capturesSearched[256];
        int captureCount = 0;

        ss->threats = threatenedSquares(board);
        MovePicker mp(*tables, board, hashMove, ply, ss, false, inCheck);
        const uint64_t pinned = board.getKingBlockers()[stm] & board.getOccupancy()[stm];
        const uint64_t checkers = board.getCheckersBB();
        const uint64_t discoverers = board.discoveredCheckCandidates();

        Move m;
        while ((m = mp.nextMove()).getData() != 0) {
            if (m.getData() == ss->excludedMove.getData()) continue;
            ss->movedPieceIndex = board.getPieceAt(m.getFrom());
            ss->capturedPieceIndex = m.isEnPassant() ? Pawn : board.getPieceAt(m.getTo());

            const bool isQuiet = m.getFlags() < FLAG_CAPTURE_MIN;
            const int histScore = isQuiet ? quietHistoryScore(*tables, stm, m, ss) : 0;
            const bool isHash = m.getData() == hashMove.getData() && hashMove.getData() != 0;
            const bool isBadCapture = !isQuiet && !isHash && !mp.seeAtLeast(0);

            if (legalMoves > 0 && depth <= SEE_PRUNING_MAX_DEPTH && !inCheck && !isPV && !isQuiet
                && !isHash && !mp.seeAtLeast(-depth * SEE_PRUNING_MULTIPLIER))
                continue;

            if (!board.isLegalFast(m, pinned, checkers)) continue;

            // Quiet-move pruning runs before makeMove, so pruned moves cost no make/unmake.
            // givesCheck is exact except castling and en passant, which count as checks.
            if (legalMoves > 0 && !inCheck && !isPV && isQuiet && !board.givesCheck(m, discoverers)) {
                const bool killer = isKiller(*tables, ply, m);

                if (depth <= HISTORY_PRUNING_MAX_DEPTH && !killer
                    && histScore < -(HISTORY_PRUNING_BASE + depth * HISTORY_PRUNING_MULTIPLIER) * depth)
                    continue;

                const int lmpThreshold = (improving ? LMP_BASE_IMPROVING : LMP_BASE_NON_IMPROVING) + (depth * LMP_DEPTH_MULTIPLIER);
                if (depth <= LMP_MIN_DEPTH && legalMoves > lmpThreshold && !killer && histScore < LMP_MIN_HISTORY)
                    continue;

                if (depth <= FUTILITY_MIN_DEPTH && std::abs(alpha) < SCORE_MATE_BOUND) {
                    const bool isAdvancedPawn = ss->movedPieceIndex == Pawn && (m.getTo() >= 48 || m.getTo() <= 15);
                    const bool exempt = isHash || killer || isAdvancedPawn || histScore > GREAT_HISTORY_SCORE;
                    if (!exempt && eval + FUTILITY_BASE_MARGIN + depth * FUTILITY_DEPTH_MARGIN <= alpha)
                        continue;
                }
            }

            GameState st;
            board.makeMove(m, st);
            legalMoves++;

            const bool givesCheck = board.isCheck();
            ss->currentMove = m;
            tables->plyMoves[ply] = m;
            if (isQuiet) quietsSearched[quietCount++] = m;

            const uint64_t nodesBeforeMove = nodesSearched;
            int extension = inCheck ? 1 : 0;
            if (seExtension != 0 && m.getData() == hashMove.getData()) extension += seExtension;
            const int newDepth = depth - 1 + extension;
            int score;

            if (legalMoves == 1) {
                score = -negamax(board, newDepth, -beta, -alpha, ply + 1, ss + 1, isPV, !isPV && !cutNode);
            } else {
                int reduction = 0;
                if (depth >= LMR_MIN_DEPTH_REDUCT && !inCheck && !givesCheck
                    && legalMoves > LMR_MIN_LEGAL_MOVES && (isQuiet || isBadCapture)) {
                    const bool createsThreat = isQuiet && attacksBiggerPiece(board, ss->movedPieceIndex, m.getTo(), stm);
                    reduction = lateMoveReduction(*tables, ss, m,
                        {depth, legalMoves, ply, histScore, isQuiet, isBadCapture, isPV, improving, cutNode, createsThreat});
                }

                score = -negamax(board, newDepth - reduction, -alpha - 1, -alpha, ply + 1, ss + 1, false, true);
                if (score > alpha && reduction > 0)
                    score = -negamax(board, newDepth, -alpha - 1, -alpha, ply + 1, ss + 1, false, !cutNode);
                if (score > alpha && score < beta)
                    score = -negamax(board, newDepth, -beta, -alpha, ply + 1, ss + 1, true);
            }

            board.unmakeMove(m);
            if (ply == 0) {
                const uint64_t spent = nodesSearched - nodesBeforeMove;
                rootMoveNodes[m.getData()] += spent;
                rootTotalNodes += spent;
            }
            if (stopSearch) return 0;

            if (score > bestScore) {
                bestScore = score;
                bestMove = m;
                if (score > alpha) {
                    if (ply == 0 && depth == rootDepth && !excludedSearch) { rootIterBest = m; rootIterScore = score; }
                    if (isPV && !excludedSearch) updatePV(*pvTable, ply, m);
                    alpha = score;
                    if (alpha >= beta) {
                        tables->failHighCount[ply]++;
                        updateCutoffHistories(*tables, board, ss, ply, depth, m,
                                              quietsSearched, quietCount, capturesSearched, captureCount);
                        break;
                    }
                }
            }

            if (m.isCapture()) capturesSearched[captureCount++] = m.getData();
        }

        if (legalMoves == 0) return excludedSearch ? alpha : (inCheck ? (-MATE_SCORE + ply) : 0);

        const TTNodeFlag flag = (bestScore >= beta) ? TT_LOWERBOUND : (bestScore > originalAlpha ? TT_EXACT : TT_UPPERBOUND);

        // Correction history learns only from quiet results the static eval could have known,
        // and only when the bound says which side of the eval the true score lies.
        if (!inCheck && !excludedSearch
            && bestMove.getFlags() < FLAG_CAPTURE_MIN
            && std::abs(bestScore) < TB_WIN_SCORE - MAX_PLY
            && std::abs(staticEval) < TB_WIN_SCORE - MAX_PLY
            && !(flag == TT_LOWERBOUND && bestScore <= staticEval)
            && !(flag == TT_UPPERBOUND && bestScore >= staticEval))
            correction.update(bestScore - staticEval, depth);

        if (!excludedSearch)
            tt.store(board.getZorbitKey(), bestMove, scoreToTT(bestScore, ply), depth, flag, rawEval);

        return bestScore;
    }
}
