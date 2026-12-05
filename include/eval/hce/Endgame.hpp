#ifndef VENGINE_EVAL_HCE_ENDGAME_H
#define VENGINE_EVAL_HCE_ENDGAME_H
#include "EvalContext.hpp"

namespace VEngine {
    class Endgame {
    public:
        // Endgame scale factor out of 128, applied to the eg score. Endgame bonus terms live in
        // evaluateEndgameTerms (PieceFeatures.hpp) so the Texel tuner can tune them.
        // TODO: add a winnability term (pawn count, pawns on both flanks, king outflanking) that
        // shrinks the eg score toward zero without changing its sign.
        static int scaleFactor(const Board& board, int phase);
    };
}
#endif // VENGINE_EVAL_HCE_ENDGAME_H
