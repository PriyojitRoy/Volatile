#ifndef VENGINE_EVAL_HCE_EVALCONTEXT_H
#define VENGINE_EVAL_HCE_EVALCONTEXT_H
#include "core/Board.hpp"

namespace VEngine {
    struct EvalContext {
        const Board& board;
        uint64_t occ;
        uint64_t pieces[2][6];
        uint64_t attacks[2][6];
        uint64_t allAttacks[2];
        uint64_t pawnAttacks[2];
        uint64_t mobilityArea[2];
        int kingSq[2];
        uint64_t kingInner[2];
        uint64_t kingOuter[2];
        uint64_t pinned[2] = {0, 0};
        // Gathered during mobility; indexed by the colour of the king being attacked.
        int kingAttackers[2] = {0, 0};
        int kingAttackUnits[2] = {0, 0};
        uint64_t kingPressure[2] = {0, 0};
    };
}
#endif // VENGINE_EVAL_HCE_EVALCONTEXT_H
