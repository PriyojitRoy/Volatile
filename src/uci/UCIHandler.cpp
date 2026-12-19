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

#include "uci/UCIHandler.hpp"

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "core/MoveGen.hpp"
#include "search/HistoryTables.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/TT.hpp"
#include "tools/Bench.hpp"
#include "uci/Logo.hpp"
#include "uci/Score.hpp"
#include "uci/commands/Commands.hpp"
#ifdef SPSA_TUNING
#include "search/TimeManagerConstants.hpp"
#endif

// Evaluation backend: USE_NNUE selects NNUE network, default is HCE
#ifdef USE_NNUE
#include "eval/nnue/Network.hpp"
#else
#include "eval/hce/EvalTrace.hpp"
#include "eval/hce/Evaluate.hpp"
#endif

namespace VEngine {

UCIHandler::UCIHandler() : isRunning(true) {
    searcher.onIteration = [](const SearchIteration& result) {
        const auto& [depth, selDepth, score, elapsed, nodesSearched, bestMove, pv] = result;
        std::cout << "info depth " << depth << " seldepth " << std::max(depth, selDepth);

        if (std::abs(score) > SCORE_MATE_BOUND) {
            int mateIn = (MATE_SCORE - std::abs(score) + 1) / 2;
            std::cout << " score mate " << (score > 0 ? mateIn : -mateIn);
        } else {
            std::cout << " score cp " << toCentipawns(score);
        }

        std::cout << " time " << elapsed << " nodes " << nodesSearched << " nps "
                  << (elapsed > 0 ? (nodesSearched * 1000LL) / elapsed : 0) << " pv";
        for (const Move& move : pv)
            std::cout << ' ' << move.toString();
        std::cout << std::endl;
    };

    Bitboard::init();
    board.initZobrist();

#ifdef USE_NNUE
    if (!Network::load("data/network-20220625.nnue")) {}
#else
    // HCE does not require loading a network file
#endif

    board.parseFen(StartFen);

    std::cout << VEngine::Constants::ENGINE_LOGO << std::endl;
    std::cout << "\033[1;36mVolatile Chess Engine By Priyojit Roy\033[0m" << std::endl;
    std::cout << "Visit the engine at: " << VEngine::Constants::ENGINE_GITHUB_LINK << std::endl;

    registerCommands();
}

void UCIHandler::registerCommands() {
    commands["uci"] = {
        "uci", "Tell engine to use the uci (universal chess interface)", [](std::istringstream&) {
            std::cout << "id name Volatile Chess Engine VCE" << std::endl;
#ifdef USE_NNUE
            std::cout << "info string WARNING: Engine compiled with USE_NNUE=ON but NNUE is currently a stub! "
                         "Evaluation will be incorrect/invalid."
                      << std::endl;
#endif
            std::cout << "option name SyzygyPath type string default <empty>" << std::endl;
            std::cout << "option name BookPath type string default <empty>" << std::endl;
#ifdef SPSA_TUNING
            std::cout << "option name ASPIRATION_BASE type spin default " << ASPIRATION_BASE << " min 10 max 100"
                      << std::endl;
            std::cout << "option name ASPIRATION_DEPTH_MULTIPLIER type spin default " << ASPIRATION_DEPTH_MULTIPLIER
                      << " min -5 max 5" << std::endl;
            std::cout << "option name ASPIRATION_STEP_DIVISOR type spin default " << ASPIRATION_STEP_DIVISOR
                      << " min 1 max 4" << std::endl;
            std::cout << "option name ASPIRATION_MAX_FAILS type spin default " << ASPIRATION_MAX_FAILS << " min 0 max 6"
                      << std::endl;
            std::cout << "option name ASPIRATION_MAX_DELTA type spin default " << ASPIRATION_MAX_DELTA
                      << " min 200 max 4000" << std::endl;
            std::cout << "option name IIR_MIN_DEPTH type spin default " << IIR_MIN_DEPTH << " min 2 max 10"
                      << std::endl;
            std::cout << "option name RAZOR_MIN_DEPTH type spin default " << RAZOR_MIN_DEPTH << " min 1 max 6"
                      << std::endl;
            std::cout << "option name NMP_MIN_DEPTH type spin default " << NMP_MIN_DEPTH << " min 1 max 6" << std::endl;
            std::cout << "option name PROBCUT_MIN_DEPTH type spin default " << PROBCUT_MIN_DEPTH << " min 1 max 10"
                      << std::endl;
            std::cout << "option name SE_MIN_DEPTH type spin default " << SE_MIN_DEPTH << " min 1 max 12" << std::endl;
            std::cout << "option name SE_TT_DEPTH_MARGIN type spin default " << SE_TT_DEPTH_MARGIN << " min 1 max 6"
                      << std::endl;
            std::cout << "option name LMP_MIN_DEPTH type spin default " << LMP_MIN_DEPTH << " min 1 max 6" << std::endl;
            std::cout << "option name LMP_MIN_HISTORY type spin default " << LMP_MIN_HISTORY << " min 400 max 4000"
                      << std::endl;
            std::cout << "option name LMP_BASE_IMPROVING type spin default " << LMP_BASE_IMPROVING << " min 1 max 8"
                      << std::endl;
            std::cout << "option name LMP_BASE_NON_IMPROVING type spin default " << LMP_BASE_NON_IMPROVING
                      << " min 1 max 8" << std::endl;
            std::cout << "option name LMP_DEPTH_MULTIPLIER type spin default " << LMP_DEPTH_MULTIPLIER << " min 1 max 5"
                      << std::endl;
            std::cout << "option name FUTILITY_MIN_DEPTH type spin default " << FUTILITY_MIN_DEPTH << " min 1 max 8"
                      << std::endl;
            std::cout << "option name QS_SEE_THRESHOLD type spin default " << QS_SEE_THRESHOLD << " min -200 max 100"
                      << std::endl;
            std::cout << "option name SEE_PRUNING_MAX_DEPTH type spin default " << SEE_PRUNING_MAX_DEPTH
                      << " min 1 max 8" << std::endl;
            std::cout << "option name GREAT_HISTORY_SCORE type spin default " << GREAT_HISTORY_SCORE
                      << " min 800 max 8000" << std::endl;
            std::cout << "option name HISTORY_MAX_BONUS type spin default " << HISTORY_MAX_BONUS
                      << " min 3276 max 32768" << std::endl;
            std::cout << "option name HISTORY_BONUS_MULT type spin default " << HISTORY_BONUS_MULT << " min 20 max 500"
                      << std::endl;
            std::cout << "option name HISTORY_AGE_DIVISOR type spin default " << HISTORY_AGE_DIVISOR << " min 1 max 16"
                      << std::endl;
            std::cout << "option name LMR_MIN_DEPTH_REDUCT type spin default " << LMR_MIN_DEPTH_REDUCT << " min 1 max 4"
                      << std::endl;
            std::cout << "option name LMR_MIN_LEGAL_MOVES type spin default " << LMR_MIN_LEGAL_MOVES << " min 1 max 8"
                      << std::endl;
            std::cout << "option name LMR_HISTORY_DIVISOR type spin default " << LMR_HISTORY_DIVISOR
                      << " min 1584 max 15842" << std::endl;
            std::cout << "option name CORR_WEIGHT_PAWN type spin default " << CORR_WEIGHT_PAWN << " min 40 max 404"
                      << std::endl;
            std::cout << "option name CORR_WEIGHT_NONPAWN type spin default " << CORR_WEIGHT_NONPAWN
                      << " min 28 max 282" << std::endl;
            std::cout << "option name CORR_WEIGHT_MINOR type spin default " << CORR_WEIGHT_MINOR << " min 36 max 360"
                      << std::endl;
            std::cout << "option name CORR_WEIGHT_MAJOR type spin default " << CORR_WEIGHT_MAJOR << " min 30 max 302"
                      << std::endl;
            std::cout << "option name CORR_EVAL_DIVISOR type spin default " << CORR_EVAL_DIVISOR << " min 409 max 4096"
                      << std::endl;
            std::cout << "option name CORR_HISTORY_DIVISOR type spin default " << CORR_HISTORY_DIVISOR
                      << " min 204 max 2048" << std::endl;
            std::cout << "option name CORR_CLAMP_LIMIT type spin default " << CORR_CLAMP_LIMIT << " min 51 max 512"
                      << std::endl;
            std::cout << "option name c1 type string default " << c1 << std::endl;
            std::cout << "option name c2 type string default " << c2 << std::endl;
            std::cout << "option name RAZOR_BASE_MARGIN type spin default " << RAZOR_BASE_MARGIN << " min 82 max 1600"
                      << std::endl;
            std::cout << "option name RAZOR_DEPTH_MULTIPLIER type spin default " << RAZOR_DEPTH_MULTIPLIER
                      << " min 50 max 600" << std::endl;
            std::cout << "option name RFP_MIN_DEPTH type spin default " << RFP_MIN_DEPTH << " min 1 max 16"
                      << std::endl;
            std::cout << "option name RFP_BASE_MARGIN type spin default " << RFP_BASE_MARGIN << " min 28 max 600"
                      << std::endl;
            std::cout << "option name RFP_DEPTH_MULTIPLIER type spin default " << RFP_DEPTH_MULTIPLIER
                      << " min 20 max 200" << std::endl;
            std::cout << "option name NMP_BASE_MARGIN type spin default " << NMP_BASE_MARGIN << " min 42 max 800"
                      << std::endl;
            std::cout << "option name NMP_DEPTH_MULTIPLIER type spin default " << NMP_DEPTH_MULTIPLIER
                      << " min -5 max 15" << std::endl;
            std::cout << "option name NMP_BASE_REDUCTION type spin default " << NMP_BASE_REDUCTION << " min 1 max 8"
                      << std::endl;
            std::cout << "option name NMP_DEPTH_DIVISOR type spin default " << NMP_DEPTH_DIVISOR << " min 1 max 8"
                      << std::endl;
            std::cout << "option name NMP_EVAL_DIVISOR type spin default " << NMP_EVAL_DIVISOR << " min 50 max 800"
                      << std::endl;
            std::cout << "option name NMP_VERIFY_DEPTH type spin default " << NMP_VERIFY_DEPTH << " min 6 max 20"
                      << std::endl;
            std::cout << "option name PROBCUT_BASE_MARGIN type spin default " << PROBCUT_BASE_MARGIN
                      << " min 40 max 800" << std::endl;
            std::cout << "option name PROBCUT_DEPTH_MULTIPLIER type spin default " << PROBCUT_DEPTH_MULTIPLIER
                      << " min -5 max 15" << std::endl;
            std::cout << "option name PROBCUT_REDUCTION type spin default " << PROBCUT_REDUCTION << " min 1 max 8"
                      << std::endl;
            std::cout << "option name SE_BASE_MARGIN type spin default " << SE_BASE_MARGIN << " min 3 max 64"
                      << std::endl;
            std::cout << "option name SE_DEPTH_MULTIPLIER type spin default " << SE_DEPTH_MULTIPLIER << " min -2 max 5"
                      << std::endl;
            std::cout << "option name FUTILITY_BASE_MARGIN type spin default " << FUTILITY_BASE_MARGIN
                      << " min 17 max 350" << std::endl;
            std::cout << "option name FUTILITY_DEPTH_MARGIN type spin default " << FUTILITY_DEPTH_MARGIN
                      << " min 20 max 400" << std::endl;
            std::cout << "option name SEE_PRUNING_MULTIPLIER type spin default " << SEE_PRUNING_MULTIPLIER
                      << " min 30 max 300" << std::endl;
            std::cout << "option name HISTORY_PRUNING_BASE type spin default " << HISTORY_PRUNING_BASE
                      << " min 100 max 1000" << std::endl;
            std::cout << "option name HISTORY_PRUNING_MULTIPLIER type spin default " << HISTORY_PRUNING_MULTIPLIER
                      << " min -10 max 30" << std::endl;
            std::cout << "option name LMR_FAIL_HIGH_MIN type spin default " << LMR_FAIL_HIGH_MIN << " min 1 max 8"
                      << std::endl;
            std::cout << "option name CAPTURE_HISTORY_DIVISOR type spin default " << CAPTURE_HISTORY_DIVISOR
                      << " min 4 max 64" << std::endl;
            std::cout << "option name HISTORY_PRUNING_MAX_DEPTH type spin default " << HISTORY_PRUNING_MAX_DEPTH
                      << " min 1 max 12" << std::endl;
            std::cout << "option name LMR_PV_REDUCT type spin default " << LMR_PV_REDUCT << " min -3 max 0"
                      << std::endl;
            std::cout << "option name LMR_NON_IMPROVING_REDUCT type spin default " << LMR_NON_IMPROVING_REDUCT
                      << " min 0 max 3" << std::endl;
            std::cout << "option name LMR_FAIL_HIGH_REDUCT type spin default " << LMR_FAIL_HIGH_REDUCT << " min 0 max 3"
                      << std::endl;
            std::cout << "option name LMR_CUTNODE_REDUCT type spin default " << LMR_CUTNODE_REDUCT << " min 0 max 3"
                      << std::endl;
            std::cout << "option name LMR_KILLER_REDUCT type spin default " << LMR_KILLER_REDUCT << " min -3 max 0"
                      << std::endl;
            std::cout << "option name LMR_BAD_CAPTURE_HIST_REDUCT type spin default " << LMR_BAD_CAPTURE_HIST_REDUCT
                      << " min 0 max 3" << std::endl;
            std::cout << "option name LMR_GOOD_CAPTURE_HIST_REDUCT type spin default " << LMR_GOOD_CAPTURE_HIST_REDUCT
                      << " min -3 max 0" << std::endl;
            std::cout << "option name LMR_BAD_CAPTURE_REDUCT type spin default " << LMR_BAD_CAPTURE_REDUCT
                      << " min 0 max 3" << std::endl;
            std::cout << "option name HISTORY_BONUS_OFFSET type spin default " << HISTORY_BONUS_OFFSET
                      << " min -500 max 1000" << std::endl;
            std::cout << "option name HISTORY_BONUS_MAX type spin default " << HISTORY_BONUS_MAX << " min 200 max 4000"
                      << std::endl;
            std::cout << "option name HISTORY_MALUS_MULT type spin default " << HISTORY_MALUS_MULT << " min 20 max 500"
                      << std::endl;
            std::cout << "option name HISTORY_MALUS_OFFSET type spin default " << HISTORY_MALUS_OFFSET
                      << " min -500 max 1000" << std::endl;
            std::cout << "option name HISTORY_MALUS_MAX type spin default " << HISTORY_MALUS_MAX << " min 200 max 4000"
                      << std::endl;

            std::cout << "option name TM_CRISIS_MULT type string default " << TM_CRISIS_MULT << std::endl;
            std::cout << "option name TM_STABLE_MOVE_THRESHOLD type string default " << TM_STABLE_MOVE_THRESHOLD
                      << std::endl;
            std::cout << "option name TM_FALLING_EVAL_SCALE type string default " << TM_FALLING_EVAL_SCALE << std::endl;
            std::cout << "option name TM_FALLING_EVAL_MIN type string default " << TM_FALLING_EVAL_MIN << std::endl;
            std::cout << "option name TM_FALLING_EVAL_MAX type string default " << TM_FALLING_EVAL_MAX << std::endl;
            std::cout << "option name TM_STABLE_EXTENSION type string default " << TM_STABLE_EXTENSION << std::endl;
            std::cout << "option name TM_CLEAR_MOVE_THRESHOLD type string default " << TM_CLEAR_MOVE_THRESHOLD
                      << std::endl;
            std::cout << "option name TM_EARLY_EXIT_REDUCTION type string default " << TM_EARLY_EXIT_REDUCTION
                      << std::endl;
            std::cout << "option name TM_OPT_CONST_A type string default " << TM_OPT_CONST_A << std::endl;
            std::cout << "option name TM_OPT_CONST_B type string default " << TM_OPT_CONST_B << std::endl;
            std::cout << "option name TM_OPT_MAX type string default " << TM_OPT_MAX << std::endl;
            std::cout << "option name TM_MAX_CONST_A type string default " << TM_MAX_CONST_A << std::endl;
            std::cout << "option name TM_MAX_CONST_B type string default " << TM_MAX_CONST_B << std::endl;
            std::cout << "option name TM_MAX_MIN type string default " << TM_MAX_MIN << std::endl;
            std::cout << "option name TM_PLY_WEIGHT_BASE type string default " << TM_PLY_WEIGHT_BASE << std::endl;
            std::cout << "option name TM_PLY_WEIGHT_MULT type string default " << TM_PLY_WEIGHT_MULT << std::endl;
            std::cout << "option name TM_PLY_WEIGHT_PEAK type string default " << TM_PLY_WEIGHT_PEAK << std::endl;
#endif
            std::cout << "option name Hash type spin default 64 min 1 max 8192" << std::endl;
            std::cout << "option name Move Overhead type spin default 50 min 0 max 5000" << std::endl;
            std::cout << "option name Threads type spin default 1 min 1 max 256" << std::endl;
            std::cout << "uciok" << std::endl;
        }};

    commands["isready"] = {"isready", "Checks if the engine is ready",
                           [](std::istringstream&) { std::cout << "readyok" << std::endl; }};

    commands["setoption"] = {"setoption name <name> [value <value>]", "Change engine parameters",
                             [this](std::istringstream& ss) { Commands::executeSetOption(*this, ss); }};

    commands["position"] = {"position [fen <fenstring> | startpos] moves <move1> ...",
                            "Set up the position on the board",
                            [this](std::istringstream& ss) { Commands::executePosition(*this, ss); }};

    commands["divide"] = {"divide <depth>", "Run divide test",
                          [this](std::istringstream& ss) { Commands::executeDivide(*this, ss); }};

    commands["mdivide"] = {"mdivide <depth>", "Run MovePicker divide test",
                           [this](std::istringstream& ss) { Commands::executeMDivide(*this, ss); }};

    commands["bench"] = {"bench [depth]", "Search the fixed bench positions and print the total node count and speed",
                         [](std::istringstream& ss) {
                             int depth;
                             if (!(ss >> depth) || depth < 1)
                                 depth = Bench::DEFAULT_DEPTH;
                             Bench::run(depth, std::cout);
                         }};

    commands["perft"] = {"perft <depth>", "Run performance test",
                         [this](std::istringstream& ss) { Commands::executePerft(*this, ss); }};

    commands["mperft"] = {"mperft <depth>", "Run MovePicker performance test",
                          [this](std::istringstream& ss) { Commands::executeMPerft(*this, ss); }};

    commands["go"] = {"go [wtime <x>] [btime <y>] [movetime <z>] ...", "Start calculating the best move",
                      [this](std::istringstream& ss) { Commands::executeGo(*this, ss); }};

    commands["stop"] = {"stop", "Stop calculating as soon as possible", [this](std::istringstream&) {
                            searcher.stopSearch = true;
                            if (searchThread.joinable())
                                searchThread.join();
                        }};

    commands["ponderhit"] = {"ponderhit",
                             "User played the expected move, engine can switch from ponder to normal search",
                             [this](std::istringstream&) {
                                 searcher.isPondering = false;
                                 searcher.startTime   = std::chrono::high_resolution_clock::now();
                             }};

    commands["ucinewgame"] = {"ucinewgame", "Clear hash tables and reset board for a new game",
                              [this](std::istringstream&) {
                                  searcher.stopSearch = true;
                                  if (searchThread.joinable())
                                      searchThread.join();
                                  searcher.tt.clear();
                                  searcher.tables = std::make_unique<HistoryTables>();
                                  searcher.setThreads(searcher.threadCount()); // fresh helper histories
                                  board.reset();
                                  board.parseFen(StartFen);
                              }};

    commands["d"] = {"d", "Display the current board in ASCII and detailed state info",
                     [this](std::istringstream& ss) { Commands::executeDisplay(*this, ss); }};

    commands["sysinfo"]  = {"sysinfo", "Show compiler, architecture, and instruction set information",
                            [this](std::istringstream& ss) { Commands::executeSysinfo(*this, ss); }};
    commands["compiler"] = commands["sysinfo"];

    commands["eval"] = {"eval", "Show the static evaluation; HCE builds break it into a table of terms",
                        [this](std::istringstream&) {
#ifdef USE_NNUE
                            int staticEval = Network::evaluate(board);
#else
                            EvalTrace::print(board, std::cout);
                            int staticEval = Evaluate::evaluate(board);
#endif
                            std::cout << "info string Static Evaluation: " << toCentipawns(staticEval) << " cp ("
                                      << staticEval << " internal units)" << std::endl;
                            if (board.getHalfMoveClock() > 0) {
                                int damped = Search::staticEvaluate(board);
                                std::cout << "info string The search uses " << toCentipawns(damped) << " cp (" << damped
                                          << " internal units) after fifty-move damping" << std::endl;
                            }
                        }};

    commands["play"]   = {"play", "Play against the engine in terminal",
                          [this](std::istringstream& ss) { Commands::executePlay(*this, ss); }};
    commands["playme"] = commands["play"];

    commands["help"] = {"help", "List all available commands and their syntax", [this](std::istringstream&) {
                            std::cout << "\nAvailable Commands:\n";
                            std::cout << "--------------------------------------------------------\n";
                            for (const auto& pair : commands) {
                                std::cout << "\033[1;33m" << pair.first << "\033[0m\n";
                                std::cout << "  Syntax: " << pair.second.syntax << "\n";
                                std::cout << "  Desc:   " << pair.second.description << "\n\n";
                            }
                            std::cout << "--------------------------------------------------------\n";
                        }};

    commands["quit"] = {"quit", "Exit the engine", [this](std::istringstream&) {
                            searcher.stopSearch = true;
                            if (searchThread.joinable())
                                searchThread.join();
                            isRunning = false;
                        }};
}

void UCIHandler::loop() {
    std::string line;
    std::string token;

    while (isRunning && std::getline(std::cin, line)) {
        std::istringstream ss(line);
        token.clear();
        ss >> token;

        if (token.empty())
            continue;

        auto it = commands.find(token);
        if (it != commands.end()) {
            it->second.handler(ss);
        } else if (!token.empty()) {
            std::cout << "Unknown command: '" << token << "'. Type 'help' for a list of commands." << std::endl;
        }
    }
}

Move UCIHandler::parseMove(const std::string& moveStr) {
    MoveList moves;
    MoveGen::generateAllMoves(board, moves);

    for (int i = 0; i < moves.size(); i++) {
        Move m = moves[i];
        if (m.toString() == moveStr) {
            return m;
        }
    }
    return Move();
}

} // namespace VEngine