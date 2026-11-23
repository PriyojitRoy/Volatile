#ifndef VOLATILE_RUNTIME_EVAL_HPP
#define VOLATILE_RUNTIME_EVAL_HPP
#include "VolatileEval.h"

namespace VEngine { class Board; }

namespace Volatile {
    struct RuntimeEndgame {
        int phase;
        int scale;
        int bonus;
        bool drawn;
    };
    
    const VEngine::Board& runtimeBoard(const std::string& fen);
    RuntimeEndgame runtimeEndgame(const VEngine::Board& board);
    RuntimeEndgame runtimeEndgame(const std::string& fen);
    parameters_t deployedParameters();
    tune_t linearScore(const coefficients_t& coefficients, const parameters_t& parameters,
                       int phase, tune_t endgameScale);
}
#endif
