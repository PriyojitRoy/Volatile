#ifndef VENGINE_EVAL_HCE_CONSTANTS_H
#define VENGINE_EVAL_HCE_CONSTANTS_H

#include <cstdint>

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
    extern const int32_t king_open_file_penalty;
    extern const int32_t king_semi_open_file_penalty;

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

    // Dynamic Imbalance
    extern const int32_t knight_pawn_scaling;
    extern const int32_t bishop_pawn_scaling;
    extern const int32_t rook_pawn_scaling;

    // Endgame Scaling
    extern const int32_t opposite_bishop_scale;    // Scale factor (0-128) for OCB endgames
    extern const int32_t endgame_tarrasch_bonus;
    extern const int32_t endgame_bad_bishop_penalty;
    extern const int32_t endgame_flank_majority_bonus;
    extern const int32_t endgame_king_penetration_bonus;
    extern const int32_t rook_pawn_no_progress;    // Penalty for R+P vs R stalemate patterns
}

#endif // VENGINE_EVAL_HCE_CONSTANTS_H
