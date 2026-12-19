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

#ifndef VENGINE_SEARCH_CONSTANTS_H
#define VENGINE_SEARCH_CONSTANTS_H

namespace VEngine {
constexpr int INF                     = 50000;
constexpr int EVAL_NONE               = INF + 1; // static eval unknown (e.g. side to move in check)
constexpr int MATE_SCORE              = 30000;
constexpr int MAX_PLY                 = 256;
constexpr int SCORE_MATE_BOUND        = 29000;
constexpr int TB_WIN_SCORE            = 20000;
constexpr int NODE_POLLING_MASK       = 2047;
constexpr int TIME_MARGIN_MS          = 15;
constexpr int MIN_ALLOC_TIME          = 10;
constexpr int HASH_MOVE_SCORE         = 2000000;
constexpr int BASE_CAPTURE_SCORE      = 1000000;
constexpr int PROMOTION_BONUS         = 900000;
constexpr int KILLER_1_SCORE          = 900000;
constexpr int KILLER_2_SCORE          = 800000;
constexpr int COUNTER_MOVE_SCORE      = 700000;
constexpr int VICTIM_VALUE_MULTIPLIER = 10;
constexpr int LMR_MAX_MOVES_CALC      = 63;
constexpr int FLAG_CAPTURE_MIN        = 4;
constexpr double OPTIMUM_TIME_RATIO   = 0.60;
constexpr int TIME_STABILITY_DEPTH    = 7;
constexpr int TIME_STABILITY_MIN      = 4;

#ifdef SPSA_TUNING
inline int ASPIRATION_MIN_DEPTH         = 5;
inline int ASPIRATION_BASE              = 34;
inline int ASPIRATION_DEPTH_MULTIPLIER  = 5;
inline int ASPIRATION_STEP_DIVISOR      = 2;
inline int ASPIRATION_MAX_FAILS         = 5;
inline int ASPIRATION_MAX_DELTA         = 1572;
inline int IIR_MIN_DEPTH                = 4;
inline int RAZOR_MIN_DEPTH              = 3;
inline int NMP_MIN_DEPTH                = 3;
inline int PROBCUT_MIN_DEPTH            = 2;
inline int SE_MIN_DEPTH                 = 7;
inline int SE_TT_DEPTH_MARGIN           = 3;
inline int LMP_MIN_DEPTH                = 5;
inline int LMP_MIN_HISTORY              = 1705;
inline int LMP_BASE_IMPROVING           = 7;
inline int LMP_BASE_NON_IMPROVING       = 4;
inline int LMP_DEPTH_MULTIPLIER         = 2;
inline int FUTILITY_MIN_DEPTH           = 4;
inline int QS_SEE_THRESHOLD             = 0;
inline int SEE_PRUNING_MAX_DEPTH        = 6;
inline int GREAT_HISTORY_SCORE          = 1737;
inline int HISTORY_MAX_BONUS            = 12277;
inline int HISTORY_BONUS_MULT           = 170;
inline int HISTORY_AGE_DIVISOR          = 2;
inline int LMR_MIN_DEPTH_REDUCT         = 1;
inline int LMR_MIN_LEGAL_MOVES          = 2;
inline int LMR_HISTORY_DIVISOR          = 2784;
inline int CORR_WEIGHT_PAWN             = 274;
inline int CORR_WEIGHT_NONPAWN          = 118;
inline int CORR_WEIGHT_MINOR            = 219;
inline int CORR_WEIGHT_MAJOR            = 167;
inline int CORR_EVAL_DIVISOR            = 758;
inline int CORR_HISTORY_DIVISOR         = 728;
inline int CORR_CLAMP_LIMIT             = 155;
inline double c1                        = 1.08934;
inline double c2                        = 2.84227;
inline int RAZOR_BASE_MARGIN            = 500;
inline int RAZOR_DEPTH_MULTIPLIER       = 300;
inline int RFP_MIN_DEPTH                = 8;
inline int RFP_BASE_MARGIN              = 42;
inline int RFP_DEPTH_MULTIPLIER         = 108;
inline int NMP_BASE_MARGIN              = 109;
inline int NMP_DEPTH_MULTIPLIER         = 9;
inline int NMP_BASE_REDUCTION           = 3;
inline int NMP_DEPTH_DIVISOR            = 6;
inline int NMP_EVAL_DIVISOR             = 192;
inline int NMP_VERIFY_DEPTH             = 12;
inline int PROBCUT_BASE_MARGIN          = 222;
inline int PROBCUT_DEPTH_MULTIPLIER     = 0;
inline int PROBCUT_REDUCTION            = 4;
inline int SE_BASE_MARGIN               = 19;
inline int SE_DEPTH_MULTIPLIER          = 4;
inline int FUTILITY_BASE_MARGIN         = 66;
inline int FUTILITY_DEPTH_MARGIN        = 161;
inline int SEE_PRUNING_MULTIPLIER       = 88;
inline int HISTORY_PRUNING_BASE         = 428;
inline int HISTORY_PRUNING_MULTIPLIER   = 9;
inline int HISTORY_PRUNING_MAX_DEPTH    = 5;
inline int CAPTURE_HISTORY_DIVISOR      = 27;
inline int LMR_FAIL_HIGH_MIN            = 2;
inline int LMR_PV_REDUCT                = -1;
inline int LMR_NON_IMPROVING_REDUCT     = 1;
inline int LMR_CUTNODE_REDUCT           = 1;
inline int LMR_FAIL_HIGH_REDUCT         = 1;
inline int LMR_KILLER_REDUCT            = -1;
inline int LMR_BAD_CAPTURE_HIST_REDUCT  = 2;
inline int LMR_GOOD_CAPTURE_HIST_REDUCT = -2;
inline int LMR_BAD_CAPTURE_REDUCT       = 1;
inline int HISTORY_BONUS_OFFSET         = 100;
inline int HISTORY_BONUS_MAX            = 1700;
inline int HISTORY_MALUS_MULT           = 170;
inline int HISTORY_MALUS_OFFSET         = 100;
inline int HISTORY_MALUS_MAX            = 1700;
#else
constexpr int ASPIRATION_MIN_DEPTH         = 5;
constexpr int ASPIRATION_BASE              = 34;
constexpr int ASPIRATION_DEPTH_MULTIPLIER  = 5;
constexpr int ASPIRATION_STEP_DIVISOR      = 2;
constexpr int ASPIRATION_MAX_FAILS         = 5;
constexpr int ASPIRATION_MAX_DELTA         = 1572;
constexpr int IIR_MIN_DEPTH                = 4;
constexpr int RAZOR_MIN_DEPTH              = 3;
constexpr int NMP_MIN_DEPTH                = 3;
constexpr int PROBCUT_MIN_DEPTH            = 2;
constexpr int SE_MIN_DEPTH                 = 7;
constexpr int SE_TT_DEPTH_MARGIN           = 3;
constexpr int LMP_MIN_DEPTH                = 5;
constexpr int LMP_MIN_HISTORY              = 1705;
constexpr int LMP_BASE_IMPROVING           = 7;
constexpr int LMP_BASE_NON_IMPROVING       = 4;
constexpr int LMP_DEPTH_MULTIPLIER         = 2;
constexpr int FUTILITY_MIN_DEPTH           = 4;
constexpr int QS_SEE_THRESHOLD             = 0;
constexpr int SEE_PRUNING_MAX_DEPTH        = 6;
constexpr int GREAT_HISTORY_SCORE          = 1737;
constexpr int HISTORY_MAX_BONUS            = 12277;
constexpr int HISTORY_BONUS_MULT           = 170;
constexpr int HISTORY_AGE_DIVISOR          = 2;
constexpr int LMR_MIN_DEPTH_REDUCT         = 1;
constexpr int LMR_MIN_LEGAL_MOVES          = 2;
constexpr int LMR_HISTORY_DIVISOR          = 2784;
constexpr int CORR_WEIGHT_PAWN             = 274;
constexpr int CORR_WEIGHT_NONPAWN          = 118;
constexpr int CORR_WEIGHT_MINOR            = 219;
constexpr int CORR_WEIGHT_MAJOR            = 167;
constexpr int CORR_EVAL_DIVISOR            = 758;
constexpr int CORR_HISTORY_DIVISOR         = 728;
constexpr int CORR_CLAMP_LIMIT             = 155;
constexpr double c1                        = 1.08934;
constexpr double c2                        = 2.84227;
constexpr int RAZOR_BASE_MARGIN            = 500;
constexpr int RAZOR_DEPTH_MULTIPLIER       = 300;
constexpr int RFP_MIN_DEPTH                = 8;
constexpr int RFP_BASE_MARGIN              = 42;
constexpr int RFP_DEPTH_MULTIPLIER         = 108;
constexpr int NMP_BASE_MARGIN              = 109;
constexpr int NMP_DEPTH_MULTIPLIER         = 9;
constexpr int NMP_BASE_REDUCTION           = 3;
constexpr int NMP_DEPTH_DIVISOR            = 6;
constexpr int NMP_EVAL_DIVISOR             = 192;
constexpr int NMP_VERIFY_DEPTH             = 12;
constexpr int PROBCUT_BASE_MARGIN          = 222;
constexpr int PROBCUT_DEPTH_MULTIPLIER     = 0;
constexpr int PROBCUT_REDUCTION            = 4;
constexpr int SE_BASE_MARGIN               = 19;
constexpr int SE_DEPTH_MULTIPLIER          = 4;
constexpr int FUTILITY_BASE_MARGIN         = 66;
constexpr int FUTILITY_DEPTH_MARGIN        = 161;
constexpr int SEE_PRUNING_MULTIPLIER       = 88;
constexpr int HISTORY_PRUNING_BASE         = 428;
constexpr int HISTORY_PRUNING_MULTIPLIER   = 9;
constexpr int HISTORY_PRUNING_MAX_DEPTH    = 5;
constexpr int CAPTURE_HISTORY_DIVISOR      = 27;
constexpr int LMR_FAIL_HIGH_MIN            = 2;
constexpr int LMR_PV_REDUCT                = -1;
constexpr int LMR_NON_IMPROVING_REDUCT     = 1;
constexpr int LMR_CUTNODE_REDUCT           = 1;
constexpr int LMR_FAIL_HIGH_REDUCT         = 1;
constexpr int LMR_KILLER_REDUCT            = -1;
constexpr int LMR_BAD_CAPTURE_HIST_REDUCT  = 2;
constexpr int LMR_GOOD_CAPTURE_HIST_REDUCT = -2;
constexpr int LMR_BAD_CAPTURE_REDUCT       = 1;
constexpr int HISTORY_BONUS_OFFSET         = 100;
constexpr int HISTORY_BONUS_MAX            = 1700;
constexpr int HISTORY_MALUS_MULT           = 170;
constexpr int HISTORY_MALUS_OFFSET         = 100;
constexpr int HISTORY_MALUS_MAX            = 1700;
#endif

} // namespace VEngine

#endif // VENGINE_SEARCH_CONSTANTS_H
