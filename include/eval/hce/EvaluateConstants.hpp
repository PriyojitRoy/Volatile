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

#ifndef VENGINE_EVAL_HCE_CONSTANTS_H
#define VENGINE_EVAL_HCE_CONSTANTS_H

#include "common.h"

namespace VEngine {
    constexpr int SPACE_MIN_PHASE = 16;
    extern const int32_t PieceValueMG[6];
    extern const int32_t PieceValueEG[6];
    extern const int32_t PSQT[6][64];
    // Piece-Square Tables & Material
    extern const int32_t mobilities[5][28];

    // Pawn Structure
    extern const int32_t passed_pawns[64];
    extern const int32_t doubled_pawn_penalty[8];
    extern const int32_t isolated_pawns[64];
    extern const int32_t phalanx_pawns[8];
    extern const int32_t blocked_passed_pawn_penalty;

    // King Safety
    extern const int32_t inner_king_zone_attacks[4];
    extern const int32_t outer_king_zone_attacks[4];
    extern const int32_t pawn_storm[64];
    extern const int32_t safety_table[100];
    extern const int attack_weights[6];
    extern const uint64_t KING_INNER_RING[64];
    extern const uint64_t KING_OUTER_RING[64];

    // Positional Features
    extern const int32_t bishop_pair;
    extern const int32_t knight_outpost;
    extern const int32_t bishop_outpost;
    extern const int32_t rook_semi_open[2];
    extern const int32_t rook_open_file;
    extern const int32_t trapped_bishop_penalty;
    extern const int32_t trapped_rook_penalty;
    extern const int32_t trapped_knight_penalty;
    extern const int32_t space_weight;

    // Threats
    extern const int32_t threats[6][6];
    extern const int32_t minor_threatens_major;
    extern const int32_t hanging_piece_penalty[6];

    // Advanced Threats & Micro-heuristics
    extern const int32_t slider_behind_pawn;
    extern const int32_t restricted_piece_penalty;
    extern const int32_t safe_pawn_push_threat;
    extern const int32_t shelter_penalty[8];

    // Side to move
    extern const int32_t tempo;

    // per square of own-king distance to the stop square, by relative rank
    extern const int32_t passed_own_king_distance[8];
    // per square of enemy-king distance to the stop square, by relative rank
    extern const int32_t passed_enemy_king_distance[8];
    extern const int32_t passed_free_path[8];   // every square up to promotion is empty
    extern const int32_t passed_safe_advance[8];   // stop square empty and not attacked by the enemy
    extern const int32_t passed_supported[8];
    extern const int32_t king_safe_checks[4];   // per safe checking square, by checking piece (N, B, R, Q)
    extern const int32_t king_weak_squares;   // king-ring square attacked by the enemy and defended only by the king
    extern const int32_t king_minor_defenders;   // own knight or bishop inside the king zone
    extern const int32_t backward_pawns[2];   // backward pawn: [0] enemy pawn ahead on the file, [1] half-open file
    // relief for hanging pieces of the side to move (they can move away), by piece
    extern const int32_t hanging_side_to_move[6];
    // rook on the relative 7th rank with the enemy king on its back rank or enemy pawns on their 7th
    extern const int32_t rook_on_seventh;
    extern const int32_t bishop_long_diagonal;   // bishop on a long diagonal seeing two centre squares through pawns
    extern const int32_t bishop_rammed_pawns;   // per own pawn on the bishop's colour that is blocked by an enemy pawn
    extern const int32_t unstoppable_passer;   // pawn that outruns a lone enemy king (rule of the square), endgame only
    extern const int32_t king_pawn_distance;   // per square from the king to its nearest own pawn, endgame
    // pawn with an open file ahead and at least as many helpers as enemy sentries, by relative rank
    extern const int32_t candidate_passers[8];
    // Dynamic Imbalance
    extern const int32_t knight_pawn_scaling;
    extern const int32_t bishop_pawn_scaling;
    extern const int32_t rook_pawn_scaling;

    // Endgame Scaling
    extern const int32_t endgame_tarrasch_bonus;
    extern const int32_t endgame_bad_bishop_penalty;
    extern const int32_t endgame_flank_majority_bonus;
    extern const int32_t endgame_king_penetration_bonus;
    extern const int32_t rook_on_queen_file;   // rook on a file with a queen of either colour
    extern const int32_t bishop_xray_pawns;   // per enemy pawn on the bishop's diagonals, ignoring pieces in between
    extern const int32_t queen_infiltration;   // queen in the enemy half on a square enemy pawns can never attack
}

#endif // VENGINE_EVAL_HCE_CONSTANTS_H
