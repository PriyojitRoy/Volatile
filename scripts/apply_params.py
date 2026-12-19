#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
#
# MIT License
#
# Copyright (c) 2026 Priyojit Roy
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

import os
import re

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.join(SCRIPT_DIR, '..')
IN_PATH = os.path.join(PROJECT_ROOT, 'tune', 'output_params.yml')
OUT_PATH = os.path.join(PROJECT_ROOT, 'src', 'eval', 'hce', 'EvaluateConstants.cpp')
OLD_CPP = os.path.join(PROJECT_ROOT, 'src', 'eval', 'hce', 'EvaluateConstants.cpp')

def apply_params():
    if not os.path.exists(IN_PATH):
        print(f"Error: {IN_PATH} does not exist. Run the tuner first.")
        return

    params = {}
    with open(IN_PATH, 'r') as f:
        for line in f:
            parts = line.strip().split()
            if len(parts) == 3:
                params[parts[0]] = (int(parts[1]), int(parts[2]))

    if not params:
        print("Error: No parameters parsed.")
        return

    # Convert back to string format for the rest of the script
    for key in params:
        mg, eg = params[key]
        params[key] = f"S({mg}, {eg})"

    # Extract untuned params from the existing C++ file so we don't lose them!
    with open(OLD_CPP, 'r') as f:
        content = f.read()
    
    def get_old_array(name, count):
        m = re.search(rf'const\s+int32_t\s+{name}\[\d+\]\s*=\s*\{{(.+?)\}};', content, re.DOTALL)
        if m: return m.group(1).strip()
        return ""

    def get_old_single(name):
        m = re.search(rf'const\s+int32_t\s+{name}\s*=\s*(S\(-?\d+,\s*-?\d+\));', content)
        if m: return m.group(1)
        return "S(0, 0)"
    

    cpp = []
    cpp.append("// ==========================================================")
    cpp.append("// AUTO-GENERATED do not edit manually")
    cpp.append("// Tuned Evaluation Constants")
    cpp.append("// ==========================================================")
    cpp.append("#include \"eval/hce/Evaluate.hpp\"")
    cpp.append("#include \"eval/hce/EvaluateConstants.hpp\"")
    cpp.append("")
    cpp.append("namespace VEngine {")

    def get_1d(prefix, count):
        return ", ".join(params[f"{prefix}_{i}"] for i in range(count))

    def get_2d(prefix, d1, d2):
        rows = []
        for r in range(d1):
            row_vals = ", ".join(params[f"{prefix}_{r}_{c}"] for c in range(d2))
            rows.append(f"        {{ {row_vals} }}")
        return ",\n".join(rows)

    cpp.append("    const int32_t PSQT[6][64] = {")
    cpp.append(get_2d("PSQT", 6, 64) + ",")
    cpp.append("    };\n")

    cpp.append("    const int32_t mobilities[5][28] = {")
    cpp.append(get_2d("mobilities", 5, 28) + ",")
    cpp.append("    };\n")

    cpp.append(f"    const int32_t bishop_pair = {params.get('bishop_pair', 'S(0, 0)')};")
    cpp.append(f"    const int32_t knight_outpost = {params.get('knight_outpost', 'S(0, 0)')};")
    cpp.append(f"    const int32_t bishop_outpost = {params.get('bishop_outpost', 'S(0, 0)')};\n")

    cpp.append("    const int32_t passed_pawns[64] = {")
    cpp.append(f"        {get_1d('passed_pawns', 64)}")
    cpp.append("    };\n")

    cpp.append(f"    const int32_t inner_king_zone_attacks[4] = {{ {get_1d('inner_king_zone_attacks', 4)} }};")
    cpp.append(f"    const int32_t outer_king_zone_attacks[4] = {{ {get_1d('outer_king_zone_attacks', 4)} }};")
    cpp.append(f"    const int32_t doubled_pawn_penalty[8] = {{ {get_1d('doubled_pawn_penalty', 8)} }};\n")

    cpp.append("    const int32_t pawn_storm[64] = {")
    cpp.append(f"        {get_1d('pawn_storm', 64)}")
    cpp.append("    };\n")

    cpp.append("    const int32_t isolated_pawns[64] = {")
    cpp.append(f"        {get_1d('isolated_pawns', 64)}")
    cpp.append("    };\n")

    cpp.append("    const int32_t threats[6][6] = {")
    cpp.append(get_2d("threats", 6, 6) + ",")
    cpp.append("    };\n")

    cpp.append(f"    const int32_t rook_semi_open[2] = {{ {get_1d('rook_semi_open', 2)} }};")
    cpp.append(f"    const int32_t rook_open_file = {params.get('rook_open_file', 'S(0, 0)')};")
    cpp.append(f"    const int32_t trapped_bishop_penalty = {params.get('trapped_bishop_penalty', 'S(0, 0)')};")
    cpp.append(f"    const int32_t trapped_rook_penalty = {params.get('trapped_rook_penalty', 'S(0, 0)')};")
    cpp.append(f"    const int32_t trapped_knight_penalty = {params.get('trapped_knight_penalty', 'S(0, 0)')};")
    cpp.append(f"    const int32_t space_weight = {params.get('space_weight', 'S(0, 0)')};")
    cpp.append(f"    const int32_t phalanx_pawns[8] = {{ {get_1d('phalanx_pawns', 8)} }};\n")
    
    # Piece values must be split from piece_value_{i} (which are S(mg, eg))
    pv_mg = []
    pv_eg = []
    for i in range(6):
        val = params.get(f'piece_value_{i}', f'S({90 if i==0 else 320 if i==1 else 330 if i==2 else 500 if i==3 else 920 if i==4 else 0}, {110 if i==0 else 290 if i==1 else 340 if i==2 else 620 if i==3 else 1000 if i==4 else 0})')
        m = re.match(r'S\((-?\d+),\s*(-?\d+)\)', val)
        if m:
            pv_mg.append(m.group(1))
            pv_eg.append(m.group(2))
        else:
            pv_mg.append('0')
            pv_eg.append('0')

    cpp.append(f"    const int32_t PieceValueMG[6] = {{ {', '.join(pv_mg)} }};")
    cpp.append(f"    const int32_t PieceValueEG[6] = {{ {', '.join(pv_eg)} }};")

    cpp.append("    const int32_t game_phase_increment[6] = { 0, 1, 1, 2, 4, 0 };")


    
    # We output blocked_passed_pawn_penalty but if it's named 'blocked_passed' we catch it.
    blocked_name = 'blocked_passed_pawn_penalty' if 'blocked_passed_pawn_penalty' in params else 'blocked_passed'
    cpp.append(f"    const int32_t minor_threatens_major = {params.get('minor_threatens_major', 'S(0, 0)')};")
    cpp.append(f"    const int32_t hanging_piece_penalty[6] = {{ {get_1d('hanging_piece_penalty', 6)} }};")
    cpp.append(f"    const int32_t shelter_penalty[8] = {{ {get_1d('shelter_penalty', 8)} }};")
    
    cpp.append(f"\n    // Advanced Threats & Micro-heuristics")
    cpp.append(f"    const int32_t slider_behind_pawn = {params.get('slider_behind_pawn', 'S(0, 0)')};")
    cpp.append(f"    const int32_t restricted_piece_penalty = {params.get('restricted_piece_penalty', 'S(0, 0)')};")
    cpp.append(f"    const int32_t safe_pawn_push_threat = {params.get('safe_pawn_push_threat', 'S(0, 0)')};")
    
    # Dynamic Imbalance written above; new tunable terms:
    cpp.append(f"    const int32_t candidate_passers[8] = {{ {get_1d('candidate_passers', 8)} }};")
    cpp.append(f"    const int32_t king_pawn_distance = {params.get('king_pawn_distance', 'S(0, 0)')};")
    cpp.append(f"    const int32_t unstoppable_passer = {params.get('unstoppable_passer', 'S(0, 0)')};")
    cpp.append(f"    const int32_t bishop_rammed_pawns = {params.get('bishop_rammed_pawns', 'S(0, 0)')};")
    cpp.append(f"    const int32_t bishop_long_diagonal = {params.get('bishop_long_diagonal', 'S(0, 0)')};")
    cpp.append(f"    const int32_t rook_on_seventh = {params.get('rook_on_seventh', 'S(0, 0)')};")
    cpp.append(f"    const int32_t hanging_side_to_move[6] = {{ {get_1d('hanging_side_to_move', 6)} }};")
    cpp.append(f"    const int32_t backward_pawns[2] = {{ {get_1d('backward_pawns', 2)} }};")
    cpp.append(f"    const int32_t king_minor_defenders = {params.get('king_minor_defenders', 'S(0, 0)')};")
    cpp.append(f"    const int32_t king_weak_squares = {params.get('king_weak_squares', 'S(0, 0)')};")
    cpp.append(f"    const int32_t king_safe_checks[4] = {{ {get_1d('king_safe_checks', 4)} }};")
    cpp.append(f"    const int32_t passed_supported[8] = {{ {get_1d('passed_supported', 8)} }};")
    cpp.append(f"    const int32_t passed_safe_advance[8] = {{ {get_1d('passed_safe_advance', 8)} }};")
    cpp.append(f"    const int32_t passed_free_path[8] = {{ {get_1d('passed_free_path', 8)} }};")
    cpp.append(f"    const int32_t passed_enemy_king_distance[8] = {{ {get_1d('passed_enemy_king_distance', 8)} }};")
    cpp.append(f"    const int32_t passed_own_king_distance[8] = {{ {get_1d('passed_own_king_distance', 8)} }};")
    cpp.append(f"\n    // Dynamic Imbalance")
    cpp.append(f"    const int32_t knight_pawn_scaling = {params.get('knight_pawn_scaling', 'S(0, 0)')};")
    cpp.append(f"    const int32_t bishop_pawn_scaling = {params.get('bishop_pawn_scaling', 'S(0, 0)')};")
    cpp.append(f"    const int32_t rook_pawn_scaling = {params.get('rook_pawn_scaling', 'S(0, 0)')};")

    cpp.append(f"    const int32_t blocked_passed_pawn_penalty = {params.get(blocked_name, 'S(0, 0)')};")
    cpp.append(f"    const int32_t endgame_tarrasch_bonus = {params.get('endgame_tarrasch_bonus', 'S(0, 40)')};")
    cpp.append(f"    const int32_t endgame_bad_bishop_penalty = {params.get('endgame_bad_bishop_penalty', 'S(0, 30)')};")
    cpp.append(f"    const int32_t endgame_flank_majority_bonus = {params.get('endgame_flank_majority_bonus', 'S(0, 50)')};")
    cpp.append(f"    const int32_t endgame_king_penetration_bonus = {params.get('endgame_king_penetration_bonus', 'S(0, 35)')};")


    cpp.append(f"    const int32_t rook_on_queen_file = {params.get('rook_on_queen_file', 'S(0, 0)')};")
    cpp.append(f"    const int32_t bishop_xray_pawns = {params.get('bishop_xray_pawns', 'S(0, 0)')};")
    cpp.append(f"    const int32_t queen_infiltration = {params.get('queen_infiltration', 'S(0, 0)')};")
    cpp.append(f"    const int32_t tempo = {params.get('tempo', 'S(0, 0)')};\n")

    cpp.append("    const int attack_weights[6] = { 0, 2, 2, 3, 5, 0 };")
    cpp.append("    const int32_t safety_table[100] = {")
    cpp.append(f"        {get_1d('safety_table', 100)}")
    cpp.append("    };")
    cpp.append("}\n")
    
    # Append the King Rings constants which are untuned static data
    cpp.append("namespace VEngine {")
    cpp.append("    const uint64_t KING_INNER_RING[64] = {")
    cpp.append("        770ULL, 1797ULL, 3594ULL, 7188ULL, 14376ULL, 28752ULL, 57504ULL, 49216ULL, ")
    cpp.append("        197123ULL, 460039ULL, 920078ULL, 1840156ULL, 3680312ULL, 7360624ULL, 14721248ULL, 12599488ULL, ")
    cpp.append("        50463488ULL, 117769984ULL, 235539968ULL, 471079936ULL, 942159872ULL, 1884319744ULL, 3768639488ULL, 3225468928ULL, ")
    cpp.append("        12918652928ULL, 30149115904ULL, 60298231808ULL, 120596463616ULL, 241192927232ULL, 482385854464ULL, 964771708928ULL, 825720045568ULL, ")
    cpp.append("        3307175149568ULL, 7718173671424ULL, 15436347342848ULL, 30872694685696ULL, 61745389371392ULL, 123490778742784ULL, 246981557485568ULL, 211384331665408ULL, ")
    cpp.append("        846636838289408ULL, 1975852459884544ULL, 3951704919769088ULL, 7903409839538176ULL, 15806819679076352ULL, 31613639358152704ULL, 63227278716305408ULL, 54114388906344448ULL, ")
    cpp.append("        216739030602088448ULL, 505818229730443264ULL, 1011636459460886528ULL, 2023272918921773056ULL, 4046545837843546112ULL, 8093091675687092224ULL, 16186183351374184448ULL, 13853283560024178688ULL, ")
    cpp.append("        144959613005987840ULL, 362258295026614272ULL, 724516590053228544ULL, 1449033180106457088ULL, 2898066360212914176ULL, 5796132720425828352ULL, 11592265440851656704ULL, 4665729213955833856ULL")
    cpp.append("    };")
    cpp.append("    const uint64_t KING_OUTER_RING[64] = {")
    cpp.append("        459780ULL, 985096ULL, 2035985ULL, 4071970ULL, 8143940ULL, 16287880ULL, 15732752ULL, 14688288ULL, ")
    cpp.append("        117703684ULL, 252184584ULL, 521212177ULL, 1042424354ULL, 2084848708ULL, 4169697416ULL, 4027584528ULL, 3760201760ULL, ")
    cpp.append("        30132143111ULL, 64559253519ULL, 133430317343ULL, 266860634686ULL, 533721269372ULL, 1067442538744ULL, 1031061639408ULL, 962611650784ULL, ")
    cpp.append("        7713828636416ULL, 16527168900864ULL, 34158161239808ULL, 68316322479616ULL, 136632644959232ULL, 273265289918464ULL, 263951779688448ULL, 246428582600704ULL, ")
    cpp.append("        1974740130922496ULL, 4230955238621184ULL, 8744489277390848ULL, 17488978554781696ULL, 34977957109563392ULL, 69955914219126784ULL, 67571655600242688ULL, 63085717145780224ULL, ")
    cpp.append("        505533473516158976ULL, 1083124541087023104ULL, 2238589255012057088ULL, 4477178510024114176ULL, 8954357020048228352ULL, 17908714040096456704ULL, 17298343833662128128ULL, 16149943589319737344ULL, ")
    cpp.append("        289360704169836544ULL, 578721412634640384ULL, 1229782998090514432ULL, 2459565996181028864ULL, 4919131992362057728ULL, 9838263984724115456ULL, 1157443727212412928ULL, 2314886354913198080ULL, ")
    cpp.append("        289363972639948800ULL, 578729044791525376ULL, 1229798258109317120ULL, 2459596516218634240ULL, 4919193032437268480ULL, 9838386064874536960ULL, 1157688987024883712ULL, 2315096499073056768ULL")
    cpp.append("    };")
    cpp.append("")
    cpp.append("}")

    with open(OUT_PATH, 'w') as f:
        f.write('\n'.join(cpp) + '\n')

    print(f"✅ Successfully wrote tuned parameters to {OUT_PATH}")

if __name__ == '__main__':
    apply_params()
