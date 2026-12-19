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
#include "search/OpeningBook.hpp"
#include "search/TT.hpp"
#include "search/Tablebase.hpp"
#include "uci/UCIHandler.hpp"
#include "uci/commands/Commands.hpp"
#ifdef SPSA_TUNING
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/TimeManagerConstants.hpp"
#endif

namespace VEngine {


    namespace Commands {
        void executeSetOption(UCIHandler& handler, std::istringstream& ss) {
            // UCI option names may contain spaces ("Move Overhead"): read words until "value".
            std::string nameToken, name, word, value;
            ss >> nameToken;
            while (ss >> word && word != "value") name += (name.empty() ? "" : " ") + word;
            std::getline(ss, value);
            value.erase(0, value.find_first_not_of(" \t"));

            while (!value.empty() && (value.back() == '\r' || value.back() == '\n' || value.back() == ' ' || value.back() == '"')) {
                value.pop_back();
            }
            
            if (name == "SyzygyPath") {
                if (!Tablebase::isLoaded()) {
                    Tablebase::init(value);
                }
            }
#ifdef SPSA_TUNING
            else if (name == "ASPIRATION_BASE") {
                ASPIRATION_BASE = std::stoi(value);
            }
            else if (name == "ASPIRATION_DEPTH_MULTIPLIER") {
                ASPIRATION_DEPTH_MULTIPLIER = std::stoi(value);
            }
            else if (name == "ASPIRATION_STEP_DIVISOR") {
                ASPIRATION_STEP_DIVISOR = std::stoi(value);
            }
            else if (name == "ASPIRATION_MAX_FAILS") {
                ASPIRATION_MAX_FAILS = std::stoi(value);
            }
            else if (name == "ASPIRATION_MAX_DELTA") {
                ASPIRATION_MAX_DELTA = std::stoi(value);
            }
            else if (name == "IIR_MIN_DEPTH") {
                IIR_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "RAZOR_MIN_DEPTH") {
                RAZOR_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "NMP_MIN_DEPTH") {
                NMP_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "PROBCUT_MIN_DEPTH") {
                PROBCUT_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "SE_MIN_DEPTH") {
                SE_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "SE_TT_DEPTH_MARGIN") {
                SE_TT_DEPTH_MARGIN = std::stoi(value);
            }
            else if (name == "LMP_MIN_DEPTH") {
                LMP_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "LMP_MIN_HISTORY") {
                LMP_MIN_HISTORY = std::stoi(value);
            }
            else if (name == "LMP_BASE_IMPROVING") {
                LMP_BASE_IMPROVING = std::stoi(value);
            }
            else if (name == "LMP_BASE_NON_IMPROVING") {
                LMP_BASE_NON_IMPROVING = std::stoi(value);
            }
            else if (name == "LMP_DEPTH_MULTIPLIER") {
                LMP_DEPTH_MULTIPLIER = std::stoi(value);
            }
            else if (name == "FUTILITY_MIN_DEPTH") {
                FUTILITY_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "QS_SEE_THRESHOLD") {
                QS_SEE_THRESHOLD = std::stoi(value);
            }
            else if (name == "SEE_PRUNING_MAX_DEPTH") {
                SEE_PRUNING_MAX_DEPTH = std::stoi(value);
            }
            else if (name == "GREAT_HISTORY_SCORE") {
                GREAT_HISTORY_SCORE = std::stoi(value);
            }
            else if (name == "HISTORY_MAX_BONUS") {
                HISTORY_MAX_BONUS = std::stoi(value);
            }
            else if (name == "HISTORY_BONUS_MULT") {
                HISTORY_BONUS_MULT = std::stoi(value);
            }
            else if (name == "HISTORY_AGE_DIVISOR") {
                HISTORY_AGE_DIVISOR = std::stoi(value);
            }
            else if (name == "LMR_MIN_DEPTH_REDUCT") {
                LMR_MIN_DEPTH_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_MIN_LEGAL_MOVES") {
                LMR_MIN_LEGAL_MOVES = std::stoi(value);
            }
            else if (name == "LMR_HISTORY_DIVISOR") {
                LMR_HISTORY_DIVISOR = std::stoi(value);
            }
            else if (name == "CORR_WEIGHT_PAWN") {
                CORR_WEIGHT_PAWN = std::stoi(value);
            }
            else if (name == "CORR_WEIGHT_NONPAWN") {
                CORR_WEIGHT_NONPAWN = std::stoi(value);
            }
            else if (name == "CORR_WEIGHT_MINOR") {
                CORR_WEIGHT_MINOR = std::stoi(value);
            }
            else if (name == "CORR_WEIGHT_MAJOR") {
                CORR_WEIGHT_MAJOR = std::stoi(value);
            }
            else if (name == "CORR_EVAL_DIVISOR") {
                CORR_EVAL_DIVISOR = std::stoi(value);
            }
            else if (name == "CORR_HISTORY_DIVISOR") {
                CORR_HISTORY_DIVISOR = std::stoi(value);
            }
            else if (name == "CORR_CLAMP_LIMIT") {
                CORR_CLAMP_LIMIT = std::stoi(value);
            }
            else if (name == "c1") {
                c1 = std::stod(value);
                updateLMRTable();
            }
            else if (name == "c2") {
                c2 = std::stod(value);
                updateLMRTable();
            }
            else if (name == "RAZOR_BASE_MARGIN") {
                RAZOR_BASE_MARGIN = std::stoi(value);
            }
            else if (name == "RAZOR_DEPTH_MULTIPLIER") {
                RAZOR_DEPTH_MULTIPLIER = std::stoi(value);
            }
            else if (name == "RFP_MIN_DEPTH") {
                RFP_MIN_DEPTH = std::stoi(value);
            }
            else if (name == "RFP_BASE_MARGIN") {
                RFP_BASE_MARGIN = std::stoi(value);
            }
            else if (name == "RFP_DEPTH_MULTIPLIER") {
                RFP_DEPTH_MULTIPLIER = std::stoi(value);
            }
            else if (name == "NMP_BASE_MARGIN") {
                NMP_BASE_MARGIN = std::stoi(value);
            }
            else if (name == "NMP_DEPTH_MULTIPLIER") {
                NMP_DEPTH_MULTIPLIER = std::stoi(value);
            }
            else if (name == "NMP_BASE_REDUCTION") {
                NMP_BASE_REDUCTION = std::stoi(value);
            }
            else if (name == "NMP_DEPTH_DIVISOR") {
                NMP_DEPTH_DIVISOR = std::stoi(value);
            }
            else if (name == "NMP_VERIFY_DEPTH") {
                NMP_VERIFY_DEPTH = std::stoi(value);
            }
            else if (name == "NMP_EVAL_DIVISOR") {
                NMP_EVAL_DIVISOR = std::stoi(value);
            }
            else if (name == "PROBCUT_BASE_MARGIN") {
                PROBCUT_BASE_MARGIN = std::stoi(value);
            }
            else if (name == "PROBCUT_DEPTH_MULTIPLIER") {
                PROBCUT_DEPTH_MULTIPLIER = std::stoi(value);
            }
            else if (name == "PROBCUT_REDUCTION") {
                PROBCUT_REDUCTION = std::stoi(value);
            }
            else if (name == "SE_BASE_MARGIN") {
                SE_BASE_MARGIN = std::stoi(value);
            }
            else if (name == "SE_DEPTH_MULTIPLIER") {
                SE_DEPTH_MULTIPLIER = std::stoi(value);
            }
            else if (name == "FUTILITY_BASE_MARGIN") {
                FUTILITY_BASE_MARGIN = std::stoi(value);
            }
            else if (name == "FUTILITY_DEPTH_MARGIN") {
                FUTILITY_DEPTH_MARGIN = std::stoi(value);
            }
            else if (name == "SEE_PRUNING_MULTIPLIER") {
                SEE_PRUNING_MULTIPLIER = std::stoi(value);
            }
            else if (name == "HISTORY_PRUNING_BASE") {
                HISTORY_PRUNING_BASE = std::stoi(value);
            }
            else if (name == "HISTORY_PRUNING_MULTIPLIER") {
                HISTORY_PRUNING_MULTIPLIER = std::stoi(value);
            }
            else if (name == "LMR_FAIL_HIGH_MIN") {
                LMR_FAIL_HIGH_MIN = std::stoi(value);
            }
            else if (name == "CAPTURE_HISTORY_DIVISOR") {
                CAPTURE_HISTORY_DIVISOR = std::stoi(value);
            }
            else if (name == "HISTORY_PRUNING_MAX_DEPTH") {
                HISTORY_PRUNING_MAX_DEPTH = std::stoi(value);
            }
            else if (name == "LMR_PV_REDUCT") {
                LMR_PV_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_NON_IMPROVING_REDUCT") {
                LMR_NON_IMPROVING_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_FAIL_HIGH_REDUCT") { 
                LMR_FAIL_HIGH_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_CUTNODE_REDUCT") {
                LMR_CUTNODE_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_KILLER_REDUCT") {
                LMR_KILLER_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_BAD_CAPTURE_HIST_REDUCT") {
                LMR_BAD_CAPTURE_HIST_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_GOOD_CAPTURE_HIST_REDUCT") {
                LMR_GOOD_CAPTURE_HIST_REDUCT = std::stoi(value);
            }
            else if (name == "LMR_BAD_CAPTURE_REDUCT") {
                LMR_BAD_CAPTURE_REDUCT = std::stoi(value);
            }
            else if (name == "HISTORY_BONUS_OFFSET") {
                HISTORY_BONUS_OFFSET = std::stoi(value);
            }
            else if (name == "HISTORY_BONUS_MAX") {
                HISTORY_BONUS_MAX = std::stoi(value);
            }
            else if (name == "HISTORY_MALUS_MULT") {
                HISTORY_MALUS_MULT = std::stoi(value);
            }
            else if (name == "HISTORY_MALUS_OFFSET") {
                HISTORY_MALUS_OFFSET = std::stoi(value);
            }
            else if (name == "HISTORY_MALUS_MAX") {
                HISTORY_MALUS_MAX = std::stoi(value);
            }
            else if (name == "TM_FALLING_EVAL_SCALE") {
                TM_FALLING_EVAL_SCALE = std::stod(value);
            }
            else if (name == "TM_FALLING_EVAL_MIN") {
                TM_FALLING_EVAL_MIN = std::stod(value);
            }
            else if (name == "TM_FALLING_EVAL_MAX") {
                TM_FALLING_EVAL_MAX = std::stod(value);
            }
            else if (name == "TM_CRISIS_MULT") {
                TM_CRISIS_MULT = std::stod(value);
            }
            else if (name == "TM_STABLE_MOVE_THRESHOLD") {
                TM_STABLE_MOVE_THRESHOLD = std::stod(value);
            }
            else if (name == "TM_STABLE_EXTENSION") {
                TM_STABLE_EXTENSION = std::stod(value);
            }
            else if (name == "TM_CLEAR_MOVE_THRESHOLD") {
                TM_CLEAR_MOVE_THRESHOLD = std::stod(value);
            }
            else if (name == "TM_EARLY_EXIT_REDUCTION") {
                TM_EARLY_EXIT_REDUCTION = std::stod(value);
            }
            else if (name == "TM_OPT_CONST_A") {
                TM_OPT_CONST_A = std::stod(value);
            }
            else if (name == "TM_OPT_CONST_B") {
                TM_OPT_CONST_B = std::stod(value);
            }
            else if (name == "TM_OPT_MAX") {
                TM_OPT_MAX = std::stod(value);
            }
            else if (name == "TM_MAX_CONST_A") {
                TM_MAX_CONST_A = std::stod(value);
            }
            else if (name == "TM_MAX_CONST_B") {
                TM_MAX_CONST_B = std::stod(value);
            }
            else if (name == "TM_MAX_MIN") {
                TM_MAX_MIN = std::stod(value);
            }
            else if (name == "TM_PLY_WEIGHT_BASE") {
                TM_PLY_WEIGHT_BASE = std::stod(value);
            }
            else if (name == "TM_PLY_WEIGHT_MULT") {
                TM_PLY_WEIGHT_MULT = std::stod(value);
            }
            else if (name == "TM_PLY_WEIGHT_PEAK") {
                TM_PLY_WEIGHT_PEAK = std::stod(value);
            }
#endif
            else if (name == "BookPath") {
                OpeningBook::init(value);
            }
            else if (name == "Threads") {
                if (handler.searchThread.joinable()) handler.searchThread.join();
                handler.searcher.setThreads(std::stoi(value));
            }
            else if (name == "Move Overhead") {
                handler.moveOverhead = std::max(0, std::stoi(value));
            }
            else if (name == "Hash") {
                int mb = std::stoi(value);
                handler.searcher.tt.resize(mb);           
                std::cout << "info string Hash successfully resized to " << mb << " MB" << std::endl;
            }
        }
    }
}
