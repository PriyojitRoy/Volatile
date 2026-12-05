#ifndef VENGINE_SEARCH_SEE_HPP
#define VENGINE_SEARCH_SEE_HPP
#include "core/Move.hpp"

namespace VEngine {
    class Board;

    // Exchange values indexed by PieceType (Pawn..King, None). SEE thresholds and
    // MVV-LVA capture ordering both use this scale (pawn = 100), not the eval scale.
    inline constexpr int SEE_VALUES[7] = {100, 305, 333, 563, 900, 20000, 0};

    int see(const Board& board, Move move);
}
#endif
