#ifndef VOLATILE_PARAMETER_LAYOUT_HPP
#define VOLATILE_PARAMETER_LAYOUT_HPP

#include "eval/hce/EvaluateConstants.hpp"
#include "core/Constants.hpp"
#include <cstddef>

namespace Volatile {

template<class Sink>
inline void visitPackedParameters(const int32_t& value, Sink& sink) {
    sink.packed(value);
}

template<class T, size_t N, class Sink>
inline void visitPackedParameters(const T (&values)[N], Sink& sink) {
    for (const auto& value : values) visitPackedParameters(value, sink);
}

template<class Sink>
inline void visitParameterLayout(Sink& sink) {
    using namespace VEngine;

    visitPackedParameters(PSQT, sink);
    visitPackedParameters(mobilities, sink);
    visitPackedParameters(bishop_pair, sink);
    visitPackedParameters(knight_outpost, sink);
    sink.reserved();
    visitPackedParameters(bishop_outpost, sink);
    visitPackedParameters(passed_pawns, sink);
    visitPackedParameters(inner_king_zone_attacks, sink);
    visitPackedParameters(outer_king_zone_attacks, sink);
    visitPackedParameters(doubled_pawn_penalty, sink);
    visitPackedParameters(pawn_storm, sink);
    visitPackedParameters(isolated_pawns, sink);
    visitPackedParameters(threats, sink);
    visitPackedParameters(rook_semi_open, sink);
    visitPackedParameters(rook_open_file, sink);
    visitPackedParameters(trapped_bishop_penalty, sink);
    visitPackedParameters(trapped_rook_penalty, sink);
    visitPackedParameters(trapped_knight_penalty, sink);
    visitPackedParameters(space_weight, sink);
    visitPackedParameters(phalanx_pawns, sink);
    visitPackedParameters(blocked_passed_pawn_penalty, sink);
    visitPackedParameters(minor_threatens_major, sink);
    visitPackedParameters(hanging_piece_penalty, sink);
    visitPackedParameters(shelter_penalty, sink);
    visitPackedParameters(safety_table, sink);
    visitPackedParameters(slider_behind_pawn, sink);
    visitPackedParameters(restricted_piece_penalty, sink);
    visitPackedParameters(safe_pawn_push_threat, sink);
    visitPackedParameters(knight_pawn_scaling, sink);
    visitPackedParameters(bishop_pawn_scaling, sink);
    visitPackedParameters(rook_pawn_scaling, sink);

    sink.endgame(endgame_tarrasch_bonus);
    sink.endgame(endgame_bad_bishop_penalty);
    sink.endgame(endgame_flank_majority_bonus);
    sink.endgame(endgame_king_penetration_bonus);

    for (int piece = Pawn; piece <= King; ++piece)
        sink.material(piece, PieceValueMG[piece], PieceValueEG[piece]);
}

}

#endif // VOLATILE_PARAMETER_LAYOUT_HPP
