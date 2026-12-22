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

#ifndef VOLATILE_EVAL_H
#define VOLATILE_EVAL_H 1

#define TAPERED 1

#include "common.h"
// texel-tuner types. base.h reads TAPERED, so the tuner files include it only
// through this header, which re-exports both.
#include "base.h"             // IWYU pragma: export
#include "external/chess.hpp" // IWYU pragma: export

namespace Volatile {
class VolatileEval {
public:
    constexpr static bool includes_additional_score      = true;
    constexpr static bool supports_external_chess_eval   = true;
    constexpr static bool retune_from_zero               = false;
    constexpr static tune_t preferred_k                  = 0;
    constexpr static int32_t max_epoch                   = 30000;
    constexpr static bool enable_qsearch                 = false;
    constexpr static bool filter_in_check                = true;
    constexpr static tune_t initial_learning_rate        = 1;
    constexpr static int32_t learning_rate_drop_interval = 4000;
    constexpr static bool adam_bias_correction           = false;
    constexpr static tune_t learning_rate_drop_ratio     = 0.5;
    constexpr static bool print_data_entries             = false;
    constexpr static int32_t data_load_print_interval    = 10000;

    static parameters_t get_initial_parameters();
    static EvalResult get_fen_eval_result(const std::string& fen);
    static EvalResult get_external_eval_result(const chess::Board& board);
    static void print_parameters(const parameters_t& parameters);
};
} // namespace Volatile

#endif // !VOLATILE_EVAL_H
