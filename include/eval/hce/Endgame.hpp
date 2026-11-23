#ifndef VENGINE_EVAL_HCE_ENDGAME_H
#define VENGINE_EVAL_HCE_ENDGAME_H
#include "EvalContext.hpp"

namespace VEngine {
    class Endgame {
    public:
        static int32_t evaluateAdvancedEndgameFundamentals(const EvalContext& ctx);
        static int scaleFactor(const Board& board, int phase);
        static int32_t fixedBonus(const EvalContext& ctx, int phase);
        static int32_t applyEndgameScaling(const EvalContext& ctx, int32_t eg_score, int phase);
    private:
        
        static int32_t evaluateRuleOfSquare(const EvalContext& ctx);
    };
}
#endif // VENGINE_EVAL_HCE_ENDGAME_H
