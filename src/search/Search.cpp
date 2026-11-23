#include "search/Search.hpp"
#include "core/MoveGen.hpp"
#include "search/TT.hpp"
#include "core/Bitboard.hpp"
#include "search/MovePicker.hpp"
#include "search/OpeningBook.hpp"
#include "search/Tablebase.hpp"
#include "search/TimeManager.hpp"

// Evaluation backend: compile with -DUSE_NNUE for NNUE, default is HCE
#ifdef USE_NNUE
#include "eval/nnue/Network.hpp"
namespace VEngine { using EvalBackend = Network; }
#else
#include "eval/hce/Evaluate.hpp"
namespace VEngine { using EvalBackend = Evaluate; }
#endif

namespace VEngine {



    static double LMRTable[MAX_PLY][MAX_PLY];


    static void updateHistory(int& currentScore, int bonus) {
        currentScore += bonus - currentScore * std::abs(bonus) / HISTORY_MAX_BONUS;
    }

    void updateLMRTable() {
        for (int depth = 1; depth < MAX_PLY; depth++) {
            for (int moves = 1; moves < MAX_PLY; moves++) {
                LMRTable[depth][moves] = c1 + std::log(depth) * std::log(moves) / std::max(0.001, (double)c2);
            }
        }
    }

    static bool initLMR() {
        updateLMRTable();
        return true;
    }
    static bool _dummyLMR = initLMR();

    Search::Search() : stopSearch(false), isPondering(false), nodesSearched(0), allocatedTime(0) {
        std::memset(tables->killers, 0, sizeof(tables->killers));
        std::memset(tables->history, 0, sizeof(tables->history));
        std::memset(tables->captureHistory, 0, sizeof(tables->captureHistory));
        std::memset(tables->contHistory, 0, sizeof(tables->contHistory));
        std::memset(tables->pawnCorrHist, 0, sizeof(tables->pawnCorrHist));
        std::memset(tables->nonPawnCorrHist, 0, sizeof(tables->nonPawnCorrHist));
        std::memset(tables->minorCorrHist, 0, sizeof(tables->minorCorrHist));
        std::memset(tables->majorCorrHist, 0, sizeof(tables->majorCorrHist));
    }
    Search::~Search() {}


    Move Search::getBestMove(Board& board, int optimumTime, int maximumTime, int maxDepth) {

        Move bookMove = OpeningBook::getBookMove(board);
        if (bookMove.getData() != 0) return bookMove;

        int totalPieces = Bitboard::countBits(board.getOccupancy()[Both]);
        if (Tablebase::isLoaded() && totalPieces <= Tablebase::MaxPieces) {
            int tbScore = 0;
            Move tbMove = Tablebase::probeRoot(board, tbScore);
            if (tbMove.getData() != 0) {
                return tbMove;
            }
        }

        tt.newSearch();

        TimeManager timeManager{optimumTime, maximumTime, optimumTime};

        std::fill(std::begin(stack), std::end(stack), Stack{});
        Stack* ss = stack + 2;

        Move ttMove;

        int ttScore;
        TTEntry ttEntry;
        if (tt.probe(board.getZorbitKey(), ttEntry)) ttMove = ttEntry.move;

        MovePicker mp(*tables, board, ttMove, 0,  ss, false, board.isCheck());
        int legalCount = 0;

        Move fallbackMove;
        Move m;
        uint64_t pinned = board.getKingBlockers()[board.getSideToMove()] & board.getOccupancy()[board.getSideToMove()];
        uint64_t checkers = board.getCheckersBB();

        while ((m = mp.nextMove()).getData() != 0) {
            if (board.isLegalFast(m, pinned, checkers)) {
                GameState st;
                board.makeMove(m, st);
                legalCount++;
                if (legalCount == 1) fallbackMove = m;
                board.unmakeMove(m);
            }
        }

        if (legalCount == 1) return fallbackMove;

        startTime = std::chrono::high_resolution_clock::now();
        allocatedTime = std::max(1, maximumTime - TIME_MARGIN_MS);
        stopSearch = false;
        nodesSearched = 0;

        std::memset(tables->killers, 0, sizeof(tables->killers));

        for (int c = 0; c < 2; c++) {
            for (int from = 0; from < 64; from++) {
                for (int to = 0; to < 64; to++) {
                    tables->history[c][from][to] /= HISTORY_AGE_DIVISOR;
                }
            }
        }

        Move bestMove = legalCount > 0 ? fallbackMove : Move();
        Move prevBestMove;
        int prevScore = 0;

        int alpha = -INF;
        int beta = INF;

        for (int depth = 1; depth <= maxDepth; depth++) {
            int score = 0;
            std::fill(rootMoveNodes.begin(), rootMoveNodes.end(), 0);
            rootTotalNodes = 0;

            if (depth >= ASPIRATION_MIN_DEPTH) {
                int delta = std::max(1, ASPIRATION_BASE + (depth * ASPIRATION_DEPTH_MULTIPLIER));
                alpha = std::max(-INF, prevScore - delta);
                beta = std::min(INF, prevScore + delta);
                int failCount = 0;

                while (true) {
                    score = negamax(board, depth, alpha, beta, 0, ss, true);
                    if (stopSearch) break;

                    if (score <= alpha) {
                        failCount++;
                        alpha = std::max(-INF, alpha - delta);
                    }
                    else if (score >= beta) {
                        failCount++;
                        beta = std::min(INF, beta + delta);
                    }
                    else {
                        break;
                    }

                    delta += delta / ASPIRATION_STEP_DIVISOR;

                    if (failCount >= ASPIRATION_MAX_FAILS || delta > ASPIRATION_MAX_DELTA) {
                        alpha = -INF;
                        beta = INF;
                    }
                }
            } else {
                alpha = -INF;
                beta = INF;
                score = negamax(board, depth, alpha, beta, 0, ss, true);
            }

            if (stopSearch) {
                if (depth > 1) {
                    bestMove = prevBestMove;
                    score = prevScore;
                }
                break;
            }

            TTEntry entry;
            if (tt.probe(board.getZorbitKey(), entry)) {
                if (entry.move.getData() != 0) {
                    MoveList initialMoves; MoveGen::generateAllMoves(board, initialMoves); for (int j = 0; j < initialMoves.size(); j++) {
                        Move validMove = initialMoves.moves[j];
                        if (validMove.getData() == entry.move.getData()) {
                            bestMove = entry.move;
                            break;
                        }
                    }
                }
            }

            auto now = std::chrono::high_resolution_clock::now();
            int elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count();

            if (optimumTime != maximumTime)
                timeManager.update(depth, rootMoveNodes[bestMove.getData()], rootTotalNodes,
                                   depth > 1 && !(bestMove == prevBestMove));

            if (onIteration) onIteration({depth, score, elapsed, nodesSearched, bestMove});

            prevBestMove = bestMove;
            prevScore = score;
            if (std::abs(score) > SCORE_MATE_BOUND) break;

            if (!isPondering && timeManager.softLimitReached(elapsed)) break;
        }

        lastEvalScore = prevScore;
        return bestMove;
    }
    void getCorrHistKeys(const Board& board, int& pawnK, int& nonPawnK, int& minorK, int& majorK) {
        pawnK = board.getPawnKey() & 16383;
        minorK = board.getMinorKey() & 16383;
        majorK = board.getMajorKey() & 16383;

        nonPawnK = (board.getMinorKey() ^ board.getMajorKey()) & 16383;
    }
    int Search::negamax(Board& board, int depth, int alpha, int beta, int ply, Stack* ss, bool isPV) {

        if (board.isInsufficientMaterial()) return 0;
        if (ply >= MAX_PLY - 1) return EvalBackend::evaluate(board);

        depth = std::min(depth, MAX_PLY - 1);
        const bool excludedSearch = ss->excludedMove.getData() != 0;
        int originalAlpha = alpha;

        nodesSearched++;
        tt.prefetch(board.getZorbitKey());

        if (maxNodesLimit > 0 && (uint64_t)nodesSearched >= maxNodesLimit) {
            stopSearch = true;
            return alpha;
        }
        if (!isPondering && ((nodesSearched & NODE_POLLING_MASK) == 0)) {
            auto now = std::chrono::high_resolution_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count() >= allocatedTime)
                stopSearch = true;
        }
        if (stopSearch) return 0;

        if (ply > 0 && (board.isThreefoldRepetition() || board.getHalfMoveClock() >= 100)) return 0;

        int mateValue = MATE_SCORE - ply;
        if (alpha < -mateValue) alpha = -mateValue;
        if (beta > mateValue - 1) beta = mateValue - 1;
        if (alpha >= beta) return alpha;

        if (ply < MAX_PLY) tables->failHighCount[ply + 1] = 0;

        int totalPieces = Bitboard::countBits(board.getOccupancy()[Both]);
        if (Tablebase::isLoaded() && totalPieces <= Tablebase::MaxPieces) {
            int tbScore;
            if (Tablebase::probeWDL(board, tbScore)) {
                if (tbScore > 0) return TB_WIN_SCORE - ply;
                if (tbScore < 0) return -TB_WIN_SCORE + ply;
                return 0;
            }
        }

        TTEntry ttEntry{};
        Move hashMove;
        bool isZugzwangRisk = (totalPieces <= 6);
        bool haveHashMove = tt.probe(board.getZorbitKey(), ttEntry);
        int ttValue = ttEntry.value;

        if (haveHashMove) {
            hashMove = ttEntry.move;
            if (ttValue > SCORE_MATE_BOUND) ttValue -= ply;
            else if (ttValue < -SCORE_MATE_BOUND) ttValue += ply;

            if (ttEntry.depth >= depth && ply > 0 && !isPV && ss->excludedMove.getData() == 0) {
                if (ttEntry.flag == TT_EXACT) return ttValue;
                if (ttEntry.flag == TT_LOWERBOUND) alpha = std::max(alpha, ttValue);
                if (ttEntry.flag == TT_UPPERBOUND) beta = std::min(beta, ttValue);
                if (alpha >= beta) return ttValue;
            }
        }

        if (!excludedSearch && depth >= IID_MIN_DEPTH && hashMove.getData() == 0 && !isZugzwangRisk) {
            int iidDepth = isPV ? (depth - IID_REDUCTION_PV) : (depth / IID_DIVISOR_NONPV);
            iidDepth = std::max(0, std::min(iidDepth, depth - 1));
            negamax(board, iidDepth, alpha, beta, ply, ss, isPV);

            haveHashMove = tt.probe(board.getZorbitKey(), ttEntry);
            if (haveHashMove) {
                hashMove = ttEntry.move;
                ttValue = ttEntry.value;
                if (ttValue > SCORE_MATE_BOUND) ttValue -= ply;
                else if (ttValue < -SCORE_MATE_BOUND) ttValue += ply;
            }
        }

        if (depth <= 0) return quiescence(board, alpha, beta, ply, ss);

        int pawnK, nonPawnK, minorK, majorK;
        getCorrHistKeys(board, pawnK, nonPawnK, minorK, majorK);
        int stm = board.getSideToMove();
        int correction = CORR_WEIGHT_PAWN * tables->pawnCorrHist[stm][pawnK] +
                         CORR_WEIGHT_NONPAWN * tables->nonPawnCorrHist[stm][nonPawnK] +
                         CORR_WEIGHT_MINOR * tables->minorCorrHist[stm][minorK] +
                         CORR_WEIGHT_MAJOR * tables->majorCorrHist[stm][majorK];

        int lazyRaw = EvalBackend::lazyEvaluate(board);
        int lazyScore = std::clamp(lazyRaw + correction / CORR_EVAL_DIVISOR, -SCORE_MATE_BOUND, SCORE_MATE_BOUND);

        int staticEval;

        if (lazyScore + LAZY_MARGIN <= alpha || lazyScore - LAZY_MARGIN >= beta) {
            staticEval = lazyScore;
        } else {
            int rawEval = EvalBackend::evaluate(board);
            staticEval = std::clamp(rawEval + correction / CORR_EVAL_DIVISOR, -SCORE_MATE_BOUND, SCORE_MATE_BOUND);
        }

        ss->staticEval = staticEval;

        bool inCheck = board.isCheck();

        bool improving = !inCheck && ply >= 2 && (ss->staticEval >= (ss - 2)->staticEval || (ss - 2)->staticEval == 0);

        int eval = staticEval;
        if (haveHashMove && !inCheck && std::abs(ttValue) < SCORE_MATE_BOUND) {
            if (ttEntry.flag != (ttValue > staticEval ? TT_UPPERBOUND : TT_LOWERBOUND)) {
                eval = ttValue;
            }
        }

        if (!excludedSearch && depth <= RAZOR_MIN_DEPTH && !isPV && !inCheck && !isZugzwangRisk && std::abs(alpha) < SCORE_MATE_BOUND) {
            int razorMargin = RAZOR_BASE_MARGIN + (RAZOR_DEPTH_MULTIPLIER * depth * depth);
            if (eval + razorMargin <= alpha) {
                int qsScore = quiescence(board, alpha, beta, ply, ss);
                if (qsScore <= alpha) return qsScore;
            }
        }

        if (!excludedSearch && depth <= RFP_MIN_DEPTH && !isPV && !inCheck && !isZugzwangRisk && std::abs(beta) < SCORE_MATE_BOUND) {
            int rfpMargin = improving
                ? (RFP_BASE_MARGIN / 2) + (RFP_DEPTH_MULTIPLIER * (depth - 1))
                : RFP_BASE_MARGIN + (RFP_DEPTH_MULTIPLIER * depth);

            rfpMargin += (depth * depth * 2);

            if (eval - rfpMargin >= beta) {
                return (eval + beta) / 2;
            }
        }

        if (!excludedSearch && (ss - 1)->currentMove.getData() != 0
            && (board.getOccupancy()[board.getSideToMove()] & ~(board.getPieces(Pawn, Both) | board.getPieces(King, Both)))
            && depth >= NMP_MIN_DEPTH && !isPV && !inCheck && ply > 0 && !isZugzwangRisk && eval >= beta) {
            GameState nullSt;
            board.makeNullMove(nullSt);
            ss->currentMove = Move();

            int R = NMP_BASE_REDUCTION + depth / NMP_DEPTH_DIVISOR + std::min(3, (eval - beta) / std::max(1, NMP_EVAL_DIVISOR));
            if(!improving) R--;
            if (eval - beta > NMP_BASE_MARGIN + (depth * NMP_DEPTH_MULTIPLIER)) R++;

            int nullScore = -negamax(board, depth - R - 1, -beta, -beta + 1, ply + 1, ss + 1 , false);
            board.unmakeNullMove();
            if (stopSearch) return 0;

            if (nullScore >= beta) {
                return (nullScore >= SCORE_MATE_BOUND) ? beta : nullScore;
            }
        }

        if (!excludedSearch && depth >= PROBCUT_MIN_DEPTH && !isPV && !inCheck && !isZugzwangRisk && std::abs(beta) < SCORE_MATE_BOUND) {
            int probBeta = beta + PROBCUT_BASE_MARGIN + (depth * PROBCUT_DEPTH_MULTIPLIER);
            int probDepth = depth - PROBCUT_REDUCTION;
            int probScore = negamax(board, probDepth, probBeta - 1, probBeta, ply, ss, false);
            if (stopSearch) return 0;

            if (probScore >= probBeta) {
                return probScore;
            }
        }

        bool isSingular = false;
        int seExtension = 0;

        bool do_singular_search = !isPV && depth >= SE_MIN_DEPTH
                                  && haveHashMove && hashMove.getData() != 0
                                  && ttEntry.depth >= depth - SE_TT_DEPTH_MARGIN
                                  && ttEntry.flag == TT_LOWERBOUND
                                  && ss->excludedMove.getData() == 0
                                  && std::abs(ttValue) < SCORE_MATE_BOUND;

        if (do_singular_search) {
            int singularBeta = std::max(-MATE_SCORE, ttValue - depth);
            int singularDepth = (depth - 1) / 2;

            ss->excludedMove = hashMove;
            int seScore = negamax(board, singularDepth, singularBeta - 1, singularBeta, ply, ss, false);
            ss->excludedMove = Move();

            if (seScore < singularBeta) {
                isSingular = true;
                seExtension = 1;
                if (!isPV && seScore < singularBeta - (SE_BASE_MARGIN + depth * SE_DEPTH_MULTIPLIER)) {
                    seExtension = 2;
                }
            }
            else if (ttValue >= beta) {
                seExtension = -2;
            }
        }

        int legalMoves = 0;
        int bestScore = -INF;
        Move bestMove;
        Move quietsSearched[256];
        int quietCount = 0;
        Move ttMove;
        int ttScore;


        if (haveHashMove) ttMove = ttEntry.move;

        MovePicker mp(*tables, board, ttMove, ply,  ss, false, inCheck);
        Move m;
        uint64_t pinned = board.getKingBlockers()[board.getSideToMove()] & board.getOccupancy()[board.getSideToMove()];
        uint64_t checkers = board.getCheckersBB();

        while ((m = mp.nextMove()).getData() != 0) {
            if (m.getData() == ss->excludedMove.getData()) continue;
            ss->movedPieceIndex = board.getPieceAt(m.getFrom());
            ss->capturedPieceIndex = board.getPieceAt(m.getTo());


            Move prevM = (ss - 1)->currentMove;
            bool isQuiet = (m.getFlags() < FLAG_CAPTURE_MIN);
            int histScore = 0;
            if (isQuiet) {
                histScore = tables->history[board.getSideToMove()][m.getFrom()][m.getTo()];
                if (prevM.getData() != 0) {
                    int prevPiece = (ss - 1)->movedPieceIndex;
                    histScore += tables->contHistory[prevPiece][prevM.getTo()][ss->movedPieceIndex][m.getTo()];
                }
            }
            bool isHash = (m.getData() == hashMove.getData() && hashMove.getData() != 0);

            int exchange = (!isQuiet && !isHash) ? mp.seeScore() : 0;
            bool isBadCapture = (!isQuiet && !isHash && exchange < 0);

            if (legalMoves > 0 && depth <= SEE_PRUNING_MAX_DEPTH && !inCheck && !isPV && !isQuiet) {
                int seeThreshold = -depth * SEE_PRUNING_MULTIPLIER;
                if (!isHash && exchange < seeThreshold) continue;
            }

            if (!board.isLegalFast(m, pinned, checkers)) continue;
            GameState st;
            board.makeMove(m, st);
            legalMoves++;

            bool givesCheck = board.isCheck();
            if (legalMoves > 1 && !givesCheck) {
                if (depth <= HISTORY_PRUNING_MAX_DEPTH && !inCheck && !isPV && isQuiet) {
                    int pruningThreshold = -(HISTORY_PRUNING_BASE + depth * HISTORY_PRUNING_MULTIPLIER) * depth;
                    if (histScore < pruningThreshold && !(tables->killers[ply][0] == m) && !(tables->killers[ply][1] == m)) {
                        board.unmakeMove(m);
                        legalMoves--;
                        continue;
                    }
                }

                int lmpThreshold = (improving ? LMP_BASE_IMPROVING : LMP_BASE_NON_IMPROVING) + (depth * LMP_DEPTH_MULTIPLIER);
                if (depth <= LMP_MIN_DEPTH && !inCheck && !isPV && isQuiet && (legalMoves - 1) > lmpThreshold) {
                    if (!(tables->killers[ply][0] == m) && !(tables->killers[ply][1] == m) && histScore < LMP_MIN_HISTORY) {
                        board.unmakeMove(m);
                        legalMoves--;
                        continue;
                    }
                }

                if (depth <= FUTILITY_MIN_DEPTH && !inCheck && !isPV && isQuiet && std::abs(alpha) < SCORE_MATE_BOUND) {
                    bool isKiller = (tables->killers[ply][0] == m || tables->killers[ply][1] == m);
                    bool isAdvancedPawn = (ss->movedPieceIndex == Pawn && (m.getTo() >= 48 || m.getTo() <= 15));
                    bool hasGreatHistory = (histScore > GREAT_HISTORY_SCORE);

                    if (!isHash && !isKiller && !isAdvancedPawn && !hasGreatHistory) {
                        int futilityMargin = FUTILITY_BASE_MARGIN + depth * FUTILITY_DEPTH_MARGIN;
                        if (eval + futilityMargin <= alpha) {
                            board.unmakeMove(m);
                            legalMoves--;
                            continue;
                        }
                    }
                }
            }

            ss->currentMove = m;
            tables->plyMoves[ply] = m;

            if (isQuiet) {
                quietsSearched[quietCount++] = m;
            }

            uint64_t nodesBeforeMove = nodesSearched;
            int extension = inCheck ? 1 : 0;
            if (isSingular && m.getData() == hashMove.getData()) extension += seExtension;
            int score;

            if (legalMoves == 1) {
                score = -negamax(board, depth - 1 + extension, -beta, -alpha, ply + 1, ss + 1, isPV);
            } else {
                int reduction = 0;

                if (depth >= LMR_MIN_DEPTH_REDUCT && !inCheck && legalMoves > LMR_MIN_LEGAL_MOVES && (isQuiet || isBadCapture)) {
                    int movesToUse = std::min(legalMoves, LMR_MAX_MOVES_CALC);
                    reduction = (int)LMRTable[depth][movesToUse];

                    if (isQuiet) {
                        reduction -= histScore / LMR_HISTORY_DIVISOR;
                    }

                    if (isPV) reduction += LMR_PV_REDUCT;
                    if (!improving) reduction += LMR_NON_IMPROVING_REDUCT;

                    if (tables->failHighCount[ply + 1] >= LMR_FAIL_HIGH_MIN) reduction += LMR_FAIL_HIGH_REDUCT;
                    if (tables->killers[ply][0] == m || tables->killers[ply][1] == m) reduction += LMR_KILLER_REDUCT;

                    if (isBadCapture) {
                        int attacker = ss->movedPieceIndex;
                        int victim = ss->capturedPieceIndex;
                        if (attacker != None && victim != None) {
                            if (tables->captureHistory[attacker][victim][m.getTo()] < 0) reduction += LMR_BAD_CAPTURE_HIST_REDUCT;
                            else if (tables->captureHistory[attacker][victim][m.getTo()] > GREAT_HISTORY_SCORE) reduction += LMR_GOOD_CAPTURE_HIST_REDUCT;
                        }
                        reduction += LMR_BAD_CAPTURE_REDUCT;
                    }

                    reduction = std::clamp(reduction, 0, depth - 2);
                }

                score = -negamax(board, depth - 1 - reduction + extension, -alpha - 1, -alpha, ply + 1, ss + 1, false);
                if (score > alpha && reduction > 0) {
                     score = -negamax(board, depth - 1 + extension, -alpha - 1, -alpha, ply + 1, ss+1, false);
                }
                if (score > alpha && score < beta) {
                     score = -negamax(board, depth - 1 + extension, -beta, -alpha, ply + 1, ss+1,true);
                }
            }

            board.unmakeMove(m);
            if (ply == 0) {
                uint64_t spent = nodesSearched - nodesBeforeMove;
                rootMoveNodes[m.getData()] += spent;
                rootTotalNodes += spent;
            }
            if (stopSearch) return 0;

            if (score > bestScore) {
                bestScore = score;
                bestMove = m;
                if (score > alpha) {
                    alpha = score;
                    if (alpha >= beta) {
                        tables->failHighCount[ply]++;
                        int cappedDepth = std::min(depth, HISTORY_BONUS_MAX_DEPTH);
                        int bonus = cappedDepth * cappedDepth * HISTORY_BONUS_MULT;
                        if (isQuiet) {
                            tables->killers[ply][1] = tables->killers[ply][0];
                            tables->killers[ply][0] = m;

                            updateHistory(tables->history[board.getSideToMove()][m.getFrom()][m.getTo()], bonus);
                            Move prevM2 = (ss - 1)->currentMove;
                            if (prevM2.getData() != 0) {
                                int prevPiece2 = (ss - 1)->movedPieceIndex;
                                updateHistory(tables->contHistory[prevPiece2][prevM2.getTo()][ss->movedPieceIndex][m.getTo()], bonus);
                            }

                            for (int idx = 0; idx < quietCount; idx++) {
                                Move quietMove = quietsSearched[idx];
                                if (quietMove.getData() != m.getData()) {
                                    updateHistory(tables->history[board.getSideToMove()][quietMove.getFrom()][quietMove.getTo()], -bonus);
                                    if (prevM2.getData() != 0) {
                                        int prevPiece2 = (ss - 1)->movedPieceIndex;
                                        updateHistory(tables->contHistory[prevPiece2][prevM2.getTo()][board.getPieceAt(quietMove.getFrom())][quietMove.getTo()], -bonus);
                                    }
                                }
                            }
                            if (ply > 0 && tables->plyMoves[ply - 1].getData() != 0) {
                                int prevPiece = board.getPieceAt(tables->plyMoves[ply - 1].getTo());
                                if (prevPiece != None) { tables->counterMoves[prevPiece][tables->plyMoves[ply - 1].getTo()] = m;

                                }
                            }
                        } else {
                            if (ss->movedPieceIndex != None && ss->capturedPieceIndex != None) {
                                updateHistory(tables->captureHistory[ss->movedPieceIndex][ss->capturedPieceIndex][m.getTo()], bonus);
                            }
                        }
                        break;
                    }
                }
            }
        }

        if (legalMoves == 0) return excludedSearch ? alpha : (inCheck ? (-MATE_SCORE + ply) : 0);

        TTNodeFlag flag = (bestScore >= beta) ? TT_LOWERBOUND : (bestScore > originalAlpha ? TT_EXACT : TT_UPPERBOUND);

        if (!inCheck && legalMoves > 0 && ss->excludedMove.getData() == 0 && bestMove.getFlags() < FLAG_CAPTURE_MIN) {
            if (!(flag == TT_LOWERBOUND && bestScore <= staticEval) &&
                !(flag == TT_UPPERBOUND && bestScore >= staticEval)) {

                int diff = std::clamp(bestScore - staticEval, -CORR_CLAMP_LIMIT, CORR_CLAMP_LIMIT);
                int stm2 = board.getSideToMove();

                tables->pawnCorrHist[stm2][pawnK] += diff - tables->pawnCorrHist[stm2][pawnK] * std::abs(diff) / CORR_HISTORY_DIVISOR;
                tables->nonPawnCorrHist[stm2][nonPawnK] += diff - tables->nonPawnCorrHist[stm2][nonPawnK] * std::abs(diff) / CORR_HISTORY_DIVISOR;
                tables->minorCorrHist[stm2][minorK] += diff - tables->minorCorrHist[stm2][minorK] * std::abs(diff) / CORR_HISTORY_DIVISOR;
                tables->majorCorrHist[stm2][majorK] += diff - tables->majorCorrHist[stm2][majorK] * std::abs(diff) / CORR_HISTORY_DIVISOR;
            }
        }

        int ttStoreValue = bestScore;
        if (ttStoreValue > SCORE_MATE_BOUND) ttStoreValue += ply;
        else if (ttStoreValue < -SCORE_MATE_BOUND) ttStoreValue -= ply;

        if (!excludedSearch)
            tt.store(board.getZorbitKey(), bestMove, (float)ttStoreValue, depth, flag);

        return bestScore;
    }
}
