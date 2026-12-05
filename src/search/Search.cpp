#include "search/Search.hpp"
#include "search/CorrectionHistory.hpp"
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
        std::memset(tables->contHistory2, 0, sizeof(tables->contHistory2));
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

        // Sends one UCI info line; the PV comes from the root PV table when it starts with `move`.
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
            onIteration({depth, score, elapsed, nodesSearched, move, pv});
        };

        for (int depth = 1; depth <= maxDepth; depth++) {
            int score = 0;
            std::fill(rootMoveNodes.begin(), rootMoveNodes.end(), 0);
            rootTotalNodes = 0;
            rootIterBest = Move();
            rootDepth = depth;
            nmpMinPly = 0;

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
            if (rootIterBest.getData() != 0) {
                bestMove = rootIterBest;
            } else if (tt.probe(board.getZorbitKey(), entry)) {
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

            report(depth, score, bestMove);

            prevBestMove = bestMove;
            prevScore = score;
            if (std::abs(score) > SCORE_MATE_BOUND) break;

            if (!isPondering && timeManager.softLimitReached(elapsed)) break;
        }

        lastEvalScore = prevScore;
        return bestMove;
    }
    int Search::negamax(Board& board, int depth, int alpha, int beta, int ply, Stack* ss, bool isPV, bool cutNode) {
        pvTable->length[ply] = ply;

        if (board.isInsufficientMaterial()) return 0;
        if (ply >= MAX_PLY - 1) return EvalBackend::evaluate(board);

        depth = std::min(depth, MAX_PLY - 1);
        const bool excludedSearch = ss->excludedMove.getData() != 0;
        int originalAlpha = alpha;

        nodesSearched++;
        tt.prefetch(board.getZorbitKey());

        if (maxNodesLimit > 0 && nodesSearched >= maxNodesLimit) {
            stopSearch = true;
            return alpha;
        }
        if (!isPondering && ((nodesSearched & NODE_POLLING_MASK) == 0)) {
            auto now = std::chrono::high_resolution_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - startTime).count() >= allocatedTime)
                stopSearch = true;
        }
        if (stopSearch) return 0;

        if (ply > 0 && (board.isSearchRepetition(ply) || board.getHalfMoveClock() >= 100)) return 0;

        int mateValue = MATE_SCORE - ply;
        if (alpha < -mateValue) alpha = -mateValue;
        if (beta > mateValue - 1) beta = mateValue - 1;
        if (alpha >= beta) return alpha;

        if (ply < MAX_PLY) tables->failHighCount[ply + 1] = 0;

        TTEntry ttEntry{};
        Move hashMove;
        bool haveHashMove = tt.probe(board.getZorbitKey(), ttEntry);
        int ttValue = ttEntry.value;

        if (haveHashMove) {
            hashMove = ttEntry.move;
            ttValue = scoreFromTT(ttValue, ply);

            if (ttEntry.depth >= depth && ply > 0 && !isPV && ss->excludedMove.getData() == 0) {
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

        const int rawEval = EvalBackend::evaluate(board);
        // Keep static evals below the decisive range so they are never mistaken for
        // mate or tablebase scores (which the TT stores relative to the node).
        const int staticEval = std::clamp(rawEval + correction.value(),
                                          -SCORE_DECISIVE + 1, SCORE_DECISIVE - 1);

        bool inCheck = board.isCheck();

        // In check the static eval is meaningless, so later plies must not compare against it.
        ss->staticEval = inCheck ? EVAL_NONE : staticEval;

        const int prevStaticEval = (ss - 2)->staticEval;
        // Plies 0-1 read the stack sentinels, which hold EVAL_NONE (unknown).
        bool improving = !inCheck && (prevStaticEval == EVAL_NONE || staticEval >= prevStaticEval);

        int eval = staticEval;
        if (haveHashMove && !inCheck && std::abs(ttValue) < SCORE_MATE_BOUND) {
            if (ttEntry.flag != (ttValue > staticEval ? TT_UPPERBOUND : TT_LOWERBOUND)) {
                eval = ttValue;
            }
        }

        if (!excludedSearch && depth <= RAZOR_MIN_DEPTH && !isPV && !inCheck && std::abs(alpha) < SCORE_MATE_BOUND) {
            int razorMargin = RAZOR_BASE_MARGIN + (RAZOR_DEPTH_MULTIPLIER * depth * depth);
            if (eval + razorMargin <= alpha) {
                int qsScore = quiescence(board, alpha, beta, ply, ss);
                if (qsScore <= alpha) return qsScore;
            }
        }

        if (!excludedSearch && depth <= RFP_MIN_DEPTH && !isPV && !inCheck && std::abs(beta) < SCORE_MATE_BOUND) {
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
            && depth >= std::max(3, NMP_MIN_DEPTH) && !isPV && !inCheck && ply > 0 && ply >= nmpMinPly && eval >= beta) {
            GameState nullSt;
            board.makeNullMove(nullSt);
            ss->currentMove = Move();

            int R = NMP_BASE_REDUCTION + depth / NMP_DEPTH_DIVISOR + std::min(3, (eval - beta) / std::max(1, NMP_EVAL_DIVISOR));
            if(!improving) R--;
            if (eval - beta > NMP_BASE_MARGIN + (depth * NMP_DEPTH_MULTIPLIER)) R++;

            const int nullDepth = std::max(1, depth - R - 1);
            int nullScore = -negamax(board, nullDepth, -beta, -beta + 1, ply + 1, ss + 1, false, !cutNode);
            board.unmakeNullMove();
            if (stopSearch) return 0;

            if (nullScore >= beta) {
                if (nullScore >= SCORE_MATE_BOUND) nullScore = beta;
                if (nmpMinPly || depth < NMP_VERIFY_DEPTH) return nullScore;

                // Verification at high depth guards against zugzwang: re-search this node
                // without the null move, with null move disabled for the next plies.
                nmpMinPly = ply + 3 * nullDepth / 4;
                int verified = negamax(board, nullDepth, beta - 1, beta, ply, ss, false, false);
                nmpMinPly = 0;
                if (stopSearch) return 0;
                if (verified >= beta) return nullScore;
            }
        }

        if (!excludedSearch && depth >= PROBCUT_MIN_DEPTH && !isPV && !inCheck && std::abs(beta) < SCORE_MATE_BOUND) {
            int probBeta = beta + PROBCUT_BASE_MARGIN + (depth * PROBCUT_DEPTH_MULTIPLIER);
            if (depth > PROBCUT_REDUCTION) {
                MovePicker captures(*tables, board, hashMove, ply, ss, true, false);
                Move capture;
                const int stm = board.getSideToMove();
                const auto pinned = board.getKingBlockers()[stm] & board.getOccupancy()[stm];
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
            }
        }

        int seExtension = 0;

        // Singular extensions run in PV and non-PV nodes (not the root). The ply cap keeps
        // repeated extensions from growing the tree without bound.
        bool do_singular_search = ply > 0 && ply < 2 * rootDepth && depth >= SE_MIN_DEPTH
                                  && haveHashMove && hashMove.getData() != 0
                                  && ttEntry.depth >= depth - SE_TT_DEPTH_MARGIN
                                  && ttEntry.flag != TT_UPPERBOUND
                                  && ss->excludedMove.getData() == 0
                                  && std::abs(ttValue) < SCORE_MATE_BOUND;

        if (do_singular_search) {
            int singularBeta = std::max(-MATE_SCORE, ttValue - depth);
            int singularDepth = (depth - 1) / 2;

            ss->excludedMove = hashMove;
            int seScore = negamax(board, singularDepth, singularBeta - 1, singularBeta, ply, ss, false, cutNode);
            ss->excludedMove = Move();
            if (stopSearch) return 0;

            if (seScore < singularBeta) {
                seExtension = 1;
                if (!isPV && seScore < singularBeta - (SE_BASE_MARGIN + depth * SE_DEPTH_MULTIPLIER)) {
                    seExtension = 2;
                }
            }
            else if (seScore >= beta) {
                // Multi-cut: another move also beats beta without the hash move.
                return seScore;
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
        uint16_t capturesSearched[256];
        int captureCount = 0;
        Move ttMove;
        int ttScore;


        if (haveHashMove) ttMove = ttEntry.move;

        MovePicker mp(*tables, board, ttMove, ply,  ss, false, inCheck);
        Move m;
        uint64_t pinned = board.getKingBlockers()[board.getSideToMove()] & board.getOccupancy()[board.getSideToMove()];
        uint64_t checkers = board.getCheckersBB();
        const uint64_t discoverers = board.discoveredCheckCandidates();

        while ((m = mp.nextMove()).getData() != 0) {
            if (m.getData() == ss->excludedMove.getData()) continue;
            ss->movedPieceIndex = board.getPieceAt(m.getFrom());
            ss->capturedPieceIndex = m.isEnPassant() ? Pawn : board.getPieceAt(m.getTo());


            Move prevM = (ss - 1)->currentMove;
            bool isQuiet = (m.getFlags() < FLAG_CAPTURE_MIN);
            int histScore = 0;
            if (isQuiet) {
                histScore = tables->history[board.getSideToMove()][m.getFrom()][m.getTo()];
                if (prevM.getData() != 0) {
                    int prevPiece = (ss - 1)->movedPieceIndex;
                    histScore += tables->contHistory[board.getSideToMove()][prevPiece][prevM.getTo()][ss->movedPieceIndex][m.getTo()];
                }
                Move ownPrev = (ss - 2)->currentMove;
                if (ownPrev.getData() != 0)
                    histScore += tables->contHistory2[board.getSideToMove()][(ss - 2)->movedPieceIndex][ownPrev.getTo()][ss->movedPieceIndex][m.getTo()];
            }
            bool isHash = (m.getData() == hashMove.getData() && hashMove.getData() != 0);

            bool isBadCapture = !isQuiet && !isHash && !mp.seeAtLeast(0);

            if (legalMoves > 0 && depth <= SEE_PRUNING_MAX_DEPTH && !inCheck && !isPV && !isQuiet) {
                int seeThreshold = -depth * SEE_PRUNING_MULTIPLIER;
                if (!isHash && !mp.seeAtLeast(seeThreshold)) continue;
            }

            if (!board.isLegalFast(m, pinned, checkers)) continue;

            // Quiet-move pruning runs before makeMove, so pruned moves cost no make/unmake.
            // givesCheck is exact except castling and en passant, which count as checks.
            if (legalMoves > 0 && !inCheck && !isPV && isQuiet && !board.givesCheck(m, discoverers)) {
                const bool isKiller = (tables->killers[ply][0] == m || tables->killers[ply][1] == m);

                if (depth <= HISTORY_PRUNING_MAX_DEPTH && !isKiller) {
                    int pruningThreshold = -(HISTORY_PRUNING_BASE + depth * HISTORY_PRUNING_MULTIPLIER) * depth;
                    if (histScore < pruningThreshold) continue;
                }

                int lmpThreshold = (improving ? LMP_BASE_IMPROVING : LMP_BASE_NON_IMPROVING) + (depth * LMP_DEPTH_MULTIPLIER);
                if (depth <= LMP_MIN_DEPTH && legalMoves > lmpThreshold && !isKiller && histScore < LMP_MIN_HISTORY)
                    continue;

                if (depth <= FUTILITY_MIN_DEPTH && std::abs(alpha) < SCORE_MATE_BOUND) {
                    bool isAdvancedPawn = (ss->movedPieceIndex == Pawn && (m.getTo() >= 48 || m.getTo() <= 15));
                    bool hasGreatHistory = (histScore > GREAT_HISTORY_SCORE);

                    if (!isHash && !isKiller && !isAdvancedPawn && !hasGreatHistory) {
                        int futilityMargin = FUTILITY_BASE_MARGIN + depth * FUTILITY_DEPTH_MARGIN;
                        if (eval + futilityMargin <= alpha) continue;
                    }
                }
            }

            GameState st;
            board.makeMove(m, st);
            legalMoves++;

            const bool givesCheck = board.isCheck();

            ss->currentMove = m;
            tables->plyMoves[ply] = m;

            if (isQuiet) {
                quietsSearched[quietCount++] = m;
            }

            uint64_t nodesBeforeMove = nodesSearched;
            int extension = inCheck ? 1 : 0;
            if (seExtension != 0 && m.getData() == hashMove.getData()) extension += seExtension;
            int score;

            if (legalMoves == 1) {
                score = -negamax(board, depth - 1 + extension, -beta, -alpha, ply + 1, ss + 1, isPV, !isPV && !cutNode);
            } else {
                int reduction = 0;

                if (depth >= LMR_MIN_DEPTH_REDUCT && !inCheck && !givesCheck && legalMoves > LMR_MIN_LEGAL_MOVES && (isQuiet || isBadCapture)) {
                    int movesToUse = std::min(legalMoves, LMR_MAX_MOVES_CALC);
                    reduction = (int)LMRTable[depth][movesToUse];

                    if (isQuiet) {
                        reduction -= histScore / LMR_HISTORY_DIVISOR;
                    }

                    if (isPV) reduction += LMR_PV_REDUCT;
                    if (!improving) reduction += LMR_NON_IMPROVING_REDUCT;
                    if (cutNode) reduction += LMR_CUTNODE_REDUCT;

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

                    // Never reduce below a 1-ply search (previously capped at half the depth).
                    reduction = std::clamp(reduction, 0, std::max(0, depth - 2));
                }

                score = -negamax(board, depth - 1 - reduction + extension, -alpha - 1, -alpha, ply + 1, ss + 1, false, true);
                if (score > alpha && reduction > 0) {
                     score = -negamax(board, depth - 1 + extension, -alpha - 1, -alpha, ply + 1, ss+1, false, !cutNode);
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
                    if (ply == 0 && depth == rootDepth && !excludedSearch) { rootIterBest = m; rootIterScore = score; }
                    if (isPV && !excludedSearch) {
                        PVTable& pv = *pvTable;
                        pv.moves[ply][ply] = m;
                        const int childLength = std::max(pv.length[ply + 1], ply + 1);
                        for (int i = ply + 1; i < childLength; ++i) pv.moves[ply][i] = pv.moves[ply + 1][i];
                        pv.length[ply] = childLength;
                    }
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
                                updateHistory(tables->contHistory[board.getSideToMove()][prevPiece2][prevM2.getTo()][ss->movedPieceIndex][m.getTo()], bonus);
                            }
                            Move ownPrev2 = (ss - 2)->currentMove;
                            if (ownPrev2.getData() != 0)
                                updateHistory(tables->contHistory2[board.getSideToMove()][(ss - 2)->movedPieceIndex][ownPrev2.getTo()][ss->movedPieceIndex][m.getTo()], bonus);

                            for (int idx = 0; idx < quietCount; idx++) {
                                Move quietMove = quietsSearched[idx];
                                if (quietMove.getData() != m.getData()) {
                                    updateHistory(tables->history[board.getSideToMove()][quietMove.getFrom()][quietMove.getTo()], -bonus);
                                    if (prevM2.getData() != 0) {
                                        int prevPiece2 = (ss - 1)->movedPieceIndex;
                                        updateHistory(tables->contHistory[board.getSideToMove()][prevPiece2][prevM2.getTo()][board.getPieceAt(quietMove.getFrom())][quietMove.getTo()], -bonus);
                                    }
                                    if (ownPrev2.getData() != 0)
                                        updateHistory(tables->contHistory2[board.getSideToMove()][(ss - 2)->movedPieceIndex][ownPrev2.getTo()][board.getPieceAt(quietMove.getFrom())][quietMove.getTo()], -bonus);
                                }
                            }
                            if (ply > 0 && tables->plyMoves[ply - 1].getData() != 0) {
                                int prevPiece = board.getPieceAt(tables->plyMoves[ply - 1].getTo());
                                if (prevPiece != None) { tables->counterMoves[prevPiece][tables->plyMoves[ply - 1].getTo()] = m;

                                }
                            }
                        }

                        int* cutoffCapture = m.isCapture() ? &tables->captureEntry(board, m) : nullptr;
                        if (cutoffCapture) updateHistory(*cutoffCapture, bonus);

                        for (int idx = 0; idx < captureCount; ++idx) {
                            int& entry = tables->captureEntry(board, Move(capturesSearched[idx]));
                            if (&entry != cutoffCapture) updateHistory(entry, -bonus);
                        }

                        break;
                    }
                }
            }

            if (m.isCapture()) capturesSearched[captureCount++] = m.getData();
        }

        if (legalMoves == 0) return excludedSearch ? alpha : (inCheck ? (-MATE_SCORE + ply) : 0);

        TTNodeFlag flag = (bestScore >= beta) ? TT_LOWERBOUND : (bestScore > originalAlpha ? TT_EXACT : TT_UPPERBOUND);

        if (!inCheck && legalMoves > 0 && ss->excludedMove.getData() == 0
            && bestMove.getFlags() < FLAG_CAPTURE_MIN
            && std::abs(bestScore) < TB_WIN_SCORE - MAX_PLY
            && std::abs(staticEval) < TB_WIN_SCORE - MAX_PLY) {
            if (!(flag == TT_LOWERBOUND && bestScore <= staticEval) &&
                !(flag == TT_UPPERBOUND && bestScore >= staticEval)) {

                correction.update(bestScore - staticEval, depth);
            }
        }

        if (!excludedSearch)
            tt.store(board.getZorbitKey(), bestMove, scoreToTT(bestScore, ply), depth, flag);

        return bestScore;
    }
}
