#ifndef VOLATILE_EVAL_H
#define VOLATILE_EVAL_H 1

#define TAPERED 1

// Include base types from the texel-tuner framework
#include "base.h"
#include "external/chess.hpp"

#include <string>
#include <vector>

namespace Volatile
{
    class VolatileEval
    {
    public:
        constexpr static bool includes_additional_score = true;
        constexpr static bool supports_external_chess_eval = true;
        constexpr static bool retune_from_zero = false;
        constexpr static tune_t preferred_k = 0;
        constexpr static int32_t max_epoch = 30000;
        constexpr static bool enable_qsearch = false;
        constexpr static bool filter_in_check = true;
        constexpr static tune_t initial_learning_rate = 1;
        constexpr static int32_t learning_rate_drop_interval = 4000;
        constexpr static bool adam_bias_correction = false;
        constexpr static tune_t learning_rate_drop_ratio = 0.5;
        constexpr static bool print_data_entries = false;
        constexpr static int32_t data_load_print_interval = 10000;

        static parameters_t get_initial_parameters();
        static EvalResult get_fen_eval_result(const std::string& fen);
        static EvalResult get_external_eval_result(const chess::Board& board);
        static void print_parameters(const parameters_t& parameters);
    };
}

#endif // !VOLATILE_EVAL_H
