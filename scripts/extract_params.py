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

import re
import os

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.join(SCRIPT_DIR, '..')
CPP_PATH = os.path.join(PROJECT_ROOT, 'src', 'eval', 'hce', 'EvaluateConstants.cpp')
OUT_PATH = os.path.join(PROJECT_ROOT, 'tune', 'input_params.yml')

S_PATTERN = re.compile(r'S\(\s*(-?\d+)\s*,\s*(-?\d+)\s*\)')

def extract():
    with open(CPP_PATH, 'r') as f:
        content = f.read()

    lines = []

    # 1. PSQT [6][64]
    match = re.search(r'const\s+int32_t\s+PSQT\[6\]\[64\]\s*=\s*\{(.+?)\};', content, re.DOTALL)
    for i, (mg, eg) in enumerate(S_PATTERN.findall(match.group(1))):
        lines.append(f"PSQT_{i//64}_{i%64} {mg} {eg}")

    # 2. Mobilities [5][28]
    match = re.search(r'const\s+int32_t\s+mobilities\[5\]\[28\]\s*=\s*\{(.+?)\};', content, re.DOTALL)
    for i, (mg, eg) in enumerate(S_PATTERN.findall(match.group(1))):
        lines.append(f"mobilities_{i//28}_{i%28} {mg} {eg}")

    def get_single(name):
        match = re.search(rf'const\s+int32_t\s+{name}\s*=\s*S\(\s*(-?\d+)\s*,\s*(-?\d+)\s*\)', content)
        return match.group(1), match.group(2)

    # 3. bishop_pair
    mg, eg = get_single('bishop_pair')
    lines.append(f"bishop_pair {mg} {eg}")

    # 4. knight_outpost
    mg_ko, eg_ko = get_single('knight_outpost')
    lines.append(f"knight_outpost {mg_ko} {eg_ko}")

    # 5. knight_outpost_true (calculated as 2x knight_outpost)
    lines.append(f"knight_outpost_true {int(mg_ko)*2} {int(eg_ko)*2}")

    # 6. bishop_outpost
    mg, eg = get_single('bishop_outpost')
    lines.append(f"bishop_outpost {mg} {eg}")

    def add_array(name, count):
        match = re.search(rf'const\s+int32_t\s+{name}\[\d+\]\s*=\s*\{{(.+?)\}};', content, re.DOTALL)
        for i, (mg, eg) in enumerate(S_PATTERN.findall(match.group(1))):
            lines.append(f"{name}_{i} {mg} {eg}")

    # 7. passed_pawns
    add_array('passed_pawns', 64)
    # 8. inner_king_zone_attacks
    add_array('inner_king_zone_attacks', 4)
    # 9. outer_king_zone_attacks
    add_array('outer_king_zone_attacks', 4)
    # 10. doubled_pawn_penalty
    add_array('doubled_pawn_penalty', 8)
    # 11. pawn_storm
    add_array('pawn_storm', 64)
    # 12. isolated_pawns
    add_array('isolated_pawns', 64)

    # 13. threats [6][6]
    match = re.search(r'const\s+int32_t\s+threats\[\d+\]\[\d+\]\s*=\s*\{(.+?)\};', content, re.DOTALL)
    for i, (mg, eg) in enumerate(S_PATTERN.findall(match.group(1))):
        lines.append(f"threats_{i//6}_{i%6} {mg} {eg}")

    # 14. rook_semi_open
    add_array('rook_semi_open', 2)

    # 15. rook_open_file
    mg, eg = get_single('rook_open_file')
    lines.append(f"rook_open_file {mg} {eg}")

    # 15b. Trapped penalties and space
    mg, eg = get_single('trapped_bishop_penalty')
    lines.append(f"trapped_bishop_penalty {mg} {eg}")
    mg, eg = get_single('trapped_rook_penalty')
    lines.append(f"trapped_rook_penalty {mg} {eg}")
    mg, eg = get_single('trapped_knight_penalty')
    lines.append(f"trapped_knight_penalty {mg} {eg}")
    mg, eg = get_single('space_weight')
    lines.append(f"space_weight {mg} {eg}")

    # 16. phalanx_pawns
    add_array('phalanx_pawns', 8)

    # 17. blocked_passed_pawn_penalty
    mg, eg = get_single('blocked_passed_pawn_penalty')
    lines.append(f"blocked_passed_pawn_penalty {mg} {eg}")

    os.makedirs(os.path.dirname(OUT_PATH), exist_ok=True)

    mg, eg = get_single('minor_threatens_major')
    lines.append(f"minor_threatens_major {mg} {eg}")
    add_array('hanging_piece_penalty', 6)
    add_array('shelter_penalty', 8)
    add_array('safety_table', 100)

    mg, eg = get_single('slider_behind_pawn')
    lines.append(f"slider_behind_pawn {mg} {eg}")
    mg, eg = get_single('restricted_piece_penalty')
    lines.append(f"restricted_piece_penalty {mg} {eg}")
    mg, eg = get_single('safe_pawn_push_threat')
    lines.append(f"safe_pawn_push_threat {mg} {eg}")
    
    mg, eg = get_single('knight_pawn_scaling')
    lines.append(f"knight_pawn_scaling {mg} {eg}")
    mg, eg = get_single('bishop_pawn_scaling')
    lines.append(f"bishop_pawn_scaling {mg} {eg}")
    mg, eg = get_single('rook_pawn_scaling')
    lines.append(f"rook_pawn_scaling {mg} {eg}")

    # The terms added with the passed-pawn and king-safety knowledge. The tuner reads
    # parameters by position, so they must stay in this order (tune/ParameterLayout.hpp).
    mg, eg = get_single('tempo')
    lines.append(f"tempo {mg} {eg}")
    for name in ('passed_own_king_distance', 'passed_enemy_king_distance', 'passed_free_path',
                 'passed_safe_advance', 'passed_supported'):
        add_array(name, 8)
    add_array('king_safe_checks', 4)
    for name in ('king_weak_squares', 'king_minor_defenders'):
        mg, eg = get_single(name)
        lines.append(f"{name} {mg} {eg}")
    add_array('backward_pawns', 2)
    add_array('hanging_side_to_move', 6)
    for name in ('rook_on_seventh', 'bishop_long_diagonal', 'bishop_rammed_pawns',
                 'unstoppable_passer', 'king_pawn_distance'):
        mg, eg = get_single(name)
        lines.append(f"{name} {mg} {eg}")
    add_array('candidate_passers', 8)

    mg, eg = get_single('endgame_tarrasch_bonus')
    lines.append(f"endgame_tarrasch_bonus {mg} {eg}")
    mg, eg = get_single('endgame_bad_bishop_penalty')
    lines.append(f"endgame_bad_bishop_penalty {mg} {eg}")
    mg, eg = get_single('endgame_flank_majority_bonus')
    lines.append(f"endgame_flank_majority_bonus {mg} {eg}")
    mg, eg = get_single('endgame_king_penetration_bonus')
    lines.append(f"endgame_king_penetration_bonus {mg} {eg}")
    match = re.search(r'const\s+int32_t\s+imbalance_ours\[\d+\]\[\d+\]\s*=\s*\{(.+?)\};', content, re.DOTALL)
    for i, (mg, eg) in enumerate(S_PATTERN.findall(match.group(1))):
        lines.append(f"imbalance_ours_{i//4}_{i%4} {mg} {eg}")
    match = re.search(r'const\s+int32_t\s+imbalance_theirs\[\d+\]\[\d+\]\s*=\s*\{(.+?)\};', content, re.DOTALL)
    for i, (mg, eg) in enumerate(S_PATTERN.findall(match.group(1))):
        lines.append(f"imbalance_theirs_{i//4}_{i%4} {mg} {eg}")

    # 18. Piece Values (MG and EG are separate arrays, must be zipped)
    mg_match = re.search(r'const\s+int32_t\s+PieceValueMG\[6\]\s*=\s*\{(.+?)\};', content, re.DOTALL)
    eg_match = re.search(r'const\s+int32_t\s+PieceValueEG\[6\]\s*=\s*\{(.+?)\};', content, re.DOTALL)
    if mg_match and eg_match:
        mg_vals = [x.strip() for x in mg_match.group(1).split(',')]
        eg_vals = [x.strip() for x in eg_match.group(1).split(',')]
        for i in range(6):
            lines.append(f"piece_value_{i} {mg_vals[i]} {eg_vals[i]}")

    with open(OUT_PATH, 'w') as f:
        f.write('\n'.join(lines) + '\n')

    print(f"✅ Extracted {len(lines)} parameters to {OUT_PATH}")

if __name__ == '__main__':
    extract()
