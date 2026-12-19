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

#ifndef VOLATILE_PARAMETER_LAYOUT_HPP
#define VOLATILE_PARAMETER_LAYOUT_HPP

#include "common.h"
#include "core/Constants.hpp"
#include "eval/hce/EvaluateConstants.hpp"

namespace Volatile {

template <class Sink> inline void visitPackedParameters(const int32_t& value, Sink& sink) {
    sink.packed(value);
}

template <class T, size_t N, class Sink> inline void visitPackedParameters(const T (&values)[N], Sink& sink) {
    for (const auto& value : values)
        visitPackedParameters(value, sink);
}

template <class Sink> inline void visitParameterLayout(Sink& sink) {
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
    visitPackedParameters(tempo, sink);

    visitPackedParameters(passed_own_king_distance, sink);
    visitPackedParameters(passed_enemy_king_distance, sink);
    visitPackedParameters(passed_free_path, sink);
    visitPackedParameters(passed_safe_advance, sink);
    visitPackedParameters(passed_supported, sink);
    visitPackedParameters(king_safe_checks, sink);
    visitPackedParameters(king_weak_squares, sink);
    visitPackedParameters(king_minor_defenders, sink);
    visitPackedParameters(backward_pawns, sink);
    visitPackedParameters(hanging_side_to_move, sink);
    visitPackedParameters(rook_on_seventh, sink);
    visitPackedParameters(bishop_long_diagonal, sink);
    visitPackedParameters(bishop_rammed_pawns, sink);
    visitPackedParameters(unstoppable_passer, sink);
    visitPackedParameters(king_pawn_distance, sink);
    visitPackedParameters(candidate_passers, sink);
    visitPackedParameters(endgame_tarrasch_bonus, sink);
    visitPackedParameters(endgame_bad_bishop_penalty, sink);
    visitPackedParameters(endgame_flank_majority_bonus, sink);
    visitPackedParameters(endgame_king_penetration_bonus, sink);
    visitPackedParameters(rook_on_queen_file, sink);
    visitPackedParameters(bishop_xray_pawns, sink);
    visitPackedParameters(queen_infiltration, sink);

    for (int piece = Pawn; piece <= King; ++piece)
        sink.material(piece, PieceValueMG[piece], PieceValueEG[piece]);
}

} // namespace Volatile

#endif // VOLATILE_PARAMETER_LAYOUT_HPP
