#include "uci/UCIHandler.hpp"
#include "core/Bitboard.hpp"
#include "core/Constants.hpp"
#include "search/TT.hpp"
#include "search/TimeManager.hpp"
#include "search/Tablebase.hpp"
#include "core/MoveGen.hpp"
#include "core/Move.hpp"
#include "uci/Logo.hpp"
#include "uci/commands/Commands.hpp"
#include <iostream>
#include <cstdlib>

// Evaluation backend: USE_NNUE selects NNUE network, default is HCE
#ifdef USE_NNUE
#include "eval/nnue/Network.hpp"
#else
#include "eval/hce/Evaluate.hpp"
#endif

namespace VEngine {



    UCIHandler::UCIHandler() : isRunning(true) {
        searcher.onIteration = [](const SearchIteration& result) {
            const auto [depth, score, elapsed, nodesSearched, bestMove] = result;
            std::cout << "info depth " << depth;

            if (std::abs(score) > SCORE_MATE_BOUND) {
                int mateIn = (MATE_SCORE - std::abs(score) + 1) / 2;
                std::cout << " score mate " << (score > 0 ? mateIn : -mateIn);
            } else {
                std::cout << " score cp " << score;
            }

            std::cout << " time " << elapsed
              << " nodes " << nodesSearched
              << " nps " << (elapsed > 0 ? (nodesSearched * 1000LL) / elapsed : 0)
              << " pv " << bestMove.toString()
              << std::endl;
        };

        Bitboard::init();
        board.initZobrist();
        
#ifdef USE_NNUE
        if(!Network::load("data/network-20220625.nnue")) {
        }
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
            "uci", 
            "Tell engine to use the uci (universal chess interface)", 
            [](std::istringstream&) {
                std::cout << "id name Volatile Chess Engine VCE" << std::endl;
#ifdef USE_NNUE
                std::cout << "info string WARNING: Engine compiled with USE_NNUE=ON but NNUE is currently a stub! Evaluation will be incorrect/invalid." << std::endl;
#endif
                std::cout << "option name SyzygyPath type string default <empty>" << std::endl;
                std::cout << "option name BookPath type string default <empty>" << std::endl;
#ifdef SPSA_TUNING
                std::cout << "option name ASPIRATION_BASE type spin default 50 min 10 max 100" << std::endl;
                std::cout << "option name ASPIRATION_DEPTH_MULTIPLIER type spin default 0 min -5 max 5" << std::endl;
                std::cout << "option name ASPIRATION_STEP_DIVISOR type spin default 2 min 1 max 4" << std::endl;
                std::cout << "option name ASPIRATION_MAX_FAILS type spin default 3 min 0 max 6" << std::endl;
                std::cout << "option name ASPIRATION_MAX_DELTA type spin default 1000 min 200 max 4000" << std::endl;
                std::cout << "option name IID_MIN_DEPTH type spin default 5 min 1 max 10" << std::endl;
                std::cout << "option name IID_REDUCTION_PV type spin default 2 min 1 max 4" << std::endl;
                std::cout << "option name IID_DIVISOR_NONPV type spin default 2 min 2 max 4" << std::endl;
                std::cout << "option name RAZOR_MIN_DEPTH type spin default 3 min 1 max 6" << std::endl;
                std::cout << "option name NMP_MIN_DEPTH type spin default 3 min 1 max 6" << std::endl;
                std::cout << "option name PROBCUT_MIN_DEPTH type spin default 5 min 1 max 10" << std::endl;
                std::cout << "option name SE_MIN_DEPTH type spin default 6 min 1 max 12" << std::endl;
                std::cout << "option name SE_TT_DEPTH_MARGIN type spin default 3 min 1 max 6" << std::endl;
                std::cout << "option name LMP_MIN_DEPTH type spin default 3 min 1 max 6" << std::endl;
                std::cout << "option name LMP_MIN_HISTORY type spin default 2000 min 400 max 4000" << std::endl;
                std::cout << "option name LMP_BASE_IMPROVING type spin default 3 min 1 max 8" << std::endl;
                std::cout << "option name LMP_BASE_NON_IMPROVING type spin default 2 min 1 max 8" << std::endl;
                std::cout << "option name LMP_DEPTH_MULTIPLIER type spin default 2 min 1 max 5" << std::endl;
                std::cout << "option name FUTILITY_MIN_DEPTH type spin default 4 min 1 max 8" << std::endl;
                std::cout << "option name QS_SEE_THRESHOLD type spin default -105 min -400 max -21" << std::endl;
                std::cout << "option name QS_BIG_DELTA type spin default 2000 min 400 max 8000" << std::endl;
                std::cout << "option name SEE_PRUNING_MAX_DEPTH type spin default 4 min 1 max 8" << std::endl;
                std::cout << "option name GREAT_HISTORY_SCORE type spin default 4000 min 800 max 8000" << std::endl;
                std::cout << "option name LAZY_MARGIN type spin default 300 min 60 max 1200" << std::endl;
                std::cout << "option name HISTORY_MAX_BONUS type spin default 16384 min 3276 max 32768" << std::endl;
                std::cout << "option name HISTORY_BONUS_MULT type spin default 1 min 1 max 5" << std::endl;
                std::cout << "option name HISTORY_BONUS_MAX_DEPTH type spin default 16 min 4 max 32" << std::endl;
                std::cout << "option name HISTORY_AGE_DIVISOR type spin default 8 min 1 max 16" << std::endl;
                std::cout << "option name LMR_MIN_DEPTH_REDUCT type spin default 2 min 1 max 4" << std::endl;
                std::cout << "option name LMR_MIN_LEGAL_MOVES type spin default 4 min 1 max 8" << std::endl;
                std::cout << "option name LMR_HISTORY_DIVISOR type spin default 7921 min 1584 max 15842" << std::endl;
                std::cout << "option name CORR_WEIGHT_PAWN type spin default 202 min 40 max 404" << std::endl;
                std::cout << "option name CORR_WEIGHT_NONPAWN type spin default 141 min 28 max 282" << std::endl;
                std::cout << "option name CORR_WEIGHT_MINOR type spin default 180 min 36 max 360" << std::endl;
                std::cout << "option name CORR_WEIGHT_MAJOR type spin default 151 min 30 max 302" << std::endl;
                std::cout << "option name CORR_EVAL_DIVISOR type spin default 2048 min 409 max 4096" << std::endl;
                std::cout << "option name CORR_HISTORY_DIVISOR type spin default 1024 min 204 max 2048" << std::endl;
                std::cout << "option name CORR_CLAMP_LIMIT type spin default 256 min 51 max 512" << std::endl;
                std::cout << "option name c1 type string default 0.75" << std::endl;
                std::cout << "option name c2 type string default 2.25" << std::endl;
                std::cout << "option name RAZOR_BASE_MARGIN type spin default 411 min 82 max 1600" << std::endl;
                std::cout << "option name RAZOR_DEPTH_MULTIPLIER type spin default 40 min 8 max 80" << std::endl;
                std::cout << "option name RFP_MIN_DEPTH type spin default 8 min 1 max 16" << std::endl;
                std::cout << "option name RFP_BASE_MARGIN type spin default 144 min 28 max 600" << std::endl;
                std::cout << "option name RFP_DEPTH_MULTIPLIER type spin default 30 min 6 max 60" << std::endl;
                std::cout << "option name NMP_BASE_MARGIN type spin default 210 min 42 max 800" << std::endl;
                std::cout << "option name NMP_DEPTH_MULTIPLIER type spin default 0 min -5 max 15" << std::endl;
                std::cout << "option name NMP_BASE_REDUCTION type spin default 4 min 1 max 8" << std::endl;
                std::cout << "option name NMP_DEPTH_DIVISOR type spin default 4 min 1 max 8" << std::endl;
                std::cout << "option name NMP_EVAL_DIVISOR type spin default 200 min 50 max 800" << std::endl;
                std::cout << "option name PROBCUT_BASE_MARGIN type spin default 200 min 40 max 800" << std::endl;
                std::cout << "option name PROBCUT_DEPTH_MULTIPLIER type spin default 0 min -5 max 15" << std::endl;
                std::cout << "option name PROBCUT_REDUCTION type spin default 4 min 1 max 8" << std::endl;
                std::cout << "option name SE_BASE_MARGIN type spin default 16 min 3 max 64" << std::endl;
                std::cout << "option name SE_DEPTH_MULTIPLIER type spin default 0 min -2 max 5" << std::endl;
                std::cout << "option name FUTILITY_BASE_MARGIN type spin default 89 min 17 max 350" << std::endl;
                std::cout << "option name FUTILITY_DEPTH_MARGIN type spin default 100 min 20 max 400" << std::endl;
                std::cout << "option name SEE_PRUNING_MULTIPLIER type spin default 350 min 70 max 700" << std::endl;
                std::cout << "option name HISTORY_PRUNING_BASE type spin default 500 min 100 max 1000" << std::endl;
                std::cout << "option name HISTORY_PRUNING_MULTIPLIER type spin default 0 min -10 max 30" << std::endl;
                std::cout << "option name LMR_FAIL_HIGH_MIN type spin default 2 min 1 max 8" << std::endl;
                std::cout << "option name CAPTURE_HISTORY_DIVISOR type spin default 16 min 4 max 64" << std::endl;
                std::cout << "option name HISTORY_PRUNING_MAX_DEPTH type spin default 6 min 1 max 12" << std::endl;
                std::cout << "option name LMR_PV_REDUCT type spin default -1 min -3 max 0" << std::endl;
                std::cout << "option name LMR_NON_IMPROVING_REDUCT type spin default 1 min 0 max 3" << std::endl;
                std::cout << "option name LMR_FAIL_HIGH_REDUCT type spin default 1 min 0 max 3" << std::endl;
                std::cout << "option name LMR_KILLER_REDUCT type spin default -1 min -3 max 0" << std::endl;
                std::cout << "option name LMR_BAD_CAPTURE_HIST_REDUCT type spin default 1 min 0 max 3" << std::endl;
                std::cout << "option name LMR_GOOD_CAPTURE_HIST_REDUCT type spin default -1 min -3 max 0" << std::endl;
                std::cout << "option name LMR_BAD_CAPTURE_REDUCT type spin default 1 min 0 max 3" << std::endl;

                std::cout << "option name TM_CRISIS_MULT type string default 1.5" << std::endl;
                std::cout << "option name TM_STABLE_MOVE_THRESHOLD type string default 0.65" << std::endl;
                std::cout << "option name TM_STABLE_EXTENSION type string default 1.3" << std::endl;
                std::cout << "option name TM_CLEAR_MOVE_THRESHOLD type string default 0.85" << std::endl;
                std::cout << "option name TM_EARLY_EXIT_REDUCTION type string default 0.7" << std::endl;
                std::cout << "option name TM_OPT_CONST_A type string default 0.0035" << std::endl;
                std::cout << "option name TM_OPT_CONST_B type string default 0.00041" << std::endl;
                std::cout << "option name TM_OPT_MAX type string default 0.0055" << std::endl;
                std::cout << "option name TM_MAX_CONST_A type string default 3.8" << std::endl;
                std::cout << "option name TM_MAX_CONST_B type string default 3.2" << std::endl;
                std::cout << "option name TM_MAX_MIN type string default 3.1" << std::endl;
                std::cout << "option name TM_PLY_WEIGHT_BASE type string default 1.0" << std::endl;
                std::cout << "option name TM_PLY_WEIGHT_MULT type string default 0.42" << std::endl;
                std::cout << "option name TM_PLY_WEIGHT_PEAK type string default 42.0" << std::endl;
#endif
                std::cout << "option name Hash type spin default 64 min 1 max 8192" << std::endl;
                std::cout << "uciok" << std::endl;
            }
        };

        commands["isready"] = {
            "isready", 
            "Checks if the engine is ready", 
            [](std::istringstream&) { std::cout << "readyok" << std::endl; }
        };

        commands["setoption"] = {
            "setoption name <name> [value <value>]", 
            "Change engine parameters", 
            [this](std::istringstream& ss) { Commands::executeSetOption(*this, ss); }
        };

        commands["position"] = {
            "position [fen <fenstring> | startpos] moves <move1> ...", 
            "Set up the position on the board", 
            [this](std::istringstream& ss) { Commands::executePosition(*this, ss); }
        };

        commands["divide"] = {
            "divide <depth>", 
            "Run divide test", 
            [this](std::istringstream& ss) { Commands::executeDivide(*this, ss); }
        };

        commands["mdivide"] = {
            "mdivide <depth>", 
            "Run MovePicker divide test", 
            [this](std::istringstream& ss) { Commands::executeMDivide(*this, ss); }
        };

        commands["perft"] = {
            "perft <depth>", 
            "Run performance test", 
            [this](std::istringstream& ss) { Commands::executePerft(*this, ss); }
        };

        commands["mperft"] = {
            "mperft <depth>", 
            "Run MovePicker performance test", 
            [this](std::istringstream& ss) { Commands::executeMPerft(*this, ss); }
        };

        commands["go"] = {
            "go [wtime <x>] [btime <y>] [movetime <z>] ...", 
            "Start calculating the best move", 
            [this](std::istringstream& ss) { Commands::executeGo(*this, ss); }
        };

        commands["stop"] = {
            "stop", 
            "Stop calculating as soon as possible", 
            [this](std::istringstream&) {
                searcher.stopSearch = true;
                if (searchThread.joinable()) searchThread.join();
            }
        };

        commands["ponderhit"] = {
            "ponderhit", 
            "User played the expected move, engine can switch from ponder to normal search", 
            [this](std::istringstream&) {
                searcher.isPondering = false;
                searcher.startTime = std::chrono::high_resolution_clock::now();
            }
        };

        commands["ucinewgame"] = {
            "ucinewgame", 
            "Clear hash tables and reset board for a new game", 
            [this](std::istringstream&) {
                searcher.stopSearch = true;
                if (searchThread.joinable()) searchThread.join();
                searcher.tt.clear();
                board.reset();
                board.parseFen(StartFen);
            }
        };

        commands["d"] = {
            "d", 
            "Display the current board in ASCII and detailed state info", 
            [this](std::istringstream& ss) { Commands::executeDisplay(*this, ss); }
        };

        commands["sysinfo"] = {
            "sysinfo", 
            "Show compiler, architecture, and instruction set information", 
            [this](std::istringstream& ss) { Commands::executeSysinfo(*this, ss); }
        };
        commands["compiler"] = commands["sysinfo"];

        commands["eval"] = {
            "eval", 
            "Show static evaluation of current position", 
            [this](std::istringstream&) {
#ifdef USE_NNUE
                int staticEval = Network::evaluate(board);
#else
                int staticEval = Evaluate::evaluate(board);
#endif
                std::cout << "info string Static Evaluation: " << staticEval << " cp" << std::endl;
            }
        };

        commands["play"] = {
            "play", 
            "Play against the engine in terminal", 
            [this](std::istringstream& ss) { Commands::executePlay(*this, ss); }
        };
        commands["playme"] = commands["play"]; 

        commands["help"] = {
            "help", 
            "List all available commands and their syntax", 
            [this](std::istringstream&) {
                std::cout << "\nAvailable Commands:\n";
                std::cout << "--------------------------------------------------------\n";
                for (const auto& pair : commands) {
                    std::cout << "\033[1;33m" << pair.first << "\033[0m\n";
                    std::cout << "  Syntax: " << pair.second.syntax << "\n";
                    std::cout << "  Desc:   " << pair.second.description << "\n\n";
                }
                std::cout << "--------------------------------------------------------\n";
            }
        };

        commands["quit"] = {
            "quit", 
            "Exit the engine", 
            [this](std::istringstream&) {
                searcher.stopSearch = true;
                if (searchThread.joinable()) searchThread.join();
                isRunning = false;
            }
        };
    }

    void UCIHandler::loop() {
        std::string line;
        std::string token;

        while (isRunning && std::getline(std::cin, line)) {
            std::istringstream ss(line);
            token.clear();
            ss >> token;

            if (token.empty()) continue;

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

}