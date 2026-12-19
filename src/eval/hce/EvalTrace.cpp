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

#include "eval/hce/EvalTrace.hpp"

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "eval/hce/Endgame.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/Evaluate.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include "eval/hce/PawnFeatures.hpp"
#include "eval/hce/PieceFeatures.hpp"
#include "uci/Score.hpp"

namespace VEngine {
    namespace {
        // A parameter table and where its values live; a visited value is credited to the
        // term whose table contains its address.
        struct Term {
            const char* group;
            const char* name;
            const int32_t* begin;
            size_t count;
        };

        template<class T>
        Term term(const char* group, const char* name, const T& values) {
            return {group, name, reinterpret_cast<const int32_t*>(&values), sizeof(T) / sizeof(int32_t)};
        }

        // Display order: groups appear in the order of their first term.
        const std::vector<Term>& terms() {
            static const std::vector<Term> list = {
                term("Pawns", "Doubled", doubled_pawn_penalty),
                term("Pawns", "Isolated", isolated_pawns),
                term("Pawns", "Phalanx", phalanx_pawns),
                term("Pawns", "Backward", backward_pawns),
                term("Passed pawns", "Passed (by square)", passed_pawns),
                term("Passed pawns", "Blocked", blocked_passed_pawn_penalty),
                term("Passed pawns", "Own king distance", passed_own_king_distance),
                term("Passed pawns", "Enemy king distance", passed_enemy_king_distance),
                term("Passed pawns", "Free path", passed_free_path),
                term("Passed pawns", "Safe advance", passed_safe_advance),
                term("Passed pawns", "Supported", passed_supported),
                term("Passed pawns", "Candidate", candidate_passers),
                term("Passed pawns", "Unstoppable", unstoppable_passer),
                term("Knights", "Outpost", knight_outpost),
                term("Knights", "Trapped", trapped_knight_penalty),
                term("Bishops", "Pair", bishop_pair),
                term("Bishops", "Outpost", bishop_outpost),
                term("Bishops", "Trapped", trapped_bishop_penalty),
                term("Bishops", "Long diagonal", bishop_long_diagonal),
                term("Bishops", "Rammed pawns on colour", bishop_rammed_pawns),
                term("Bishops", "X-ray enemy pawns", bishop_xray_pawns),
                term("Rooks", "Semi-open file", rook_semi_open),
                term("Rooks", "Open file", rook_open_file),
                term("Rooks", "Trapped", trapped_rook_penalty),
                term("Rooks", "On seventh", rook_on_seventh),
                term("Rooks", "On queen file", rook_on_queen_file),
                term("Mobility", "Mobility", mobilities),
                term("Mobility", "Restricted pieces", restricted_piece_penalty),
                term("Mobility", "Slider behind pawn", slider_behind_pawn),
                term("Mobility", "Queen infiltration", queen_infiltration),
                term("King safety", "Inner zone attacks", inner_king_zone_attacks),
                term("King safety", "Outer zone attacks", outer_king_zone_attacks),
                term("King safety", "Attack table", safety_table),
                term("King safety", "Shelter", shelter_penalty),
                term("King safety", "Pawn storm", pawn_storm),
                term("King safety", "Safe checks", king_safe_checks),
                term("King safety", "Weak ring squares", king_weak_squares),
                term("King safety", "Minor defenders", king_minor_defenders),
                term("Threats", "Threats", threats),
                term("Threats", "Minor threatens major", minor_threatens_major),
                term("Threats", "Hanging pieces", hanging_piece_penalty),
                term("Threats", "Hanging, side to move", hanging_side_to_move),
                term("Threats", "Safe pawn push threat", safe_pawn_push_threat),
                term("Space", "Space", space_weight),
                term("Imbalance", "Knight by pawns", knight_pawn_scaling),
                term("Imbalance", "Bishop by pawns", bishop_pawn_scaling),
                term("Imbalance", "Rook by pawns", rook_pawn_scaling),
                term("Endgame", "King to own pawns", king_pawn_distance),
                term("Endgame", "Tarrasch rook", endgame_tarrasch_bonus),
                term("Endgame", "Bad bishop", endgame_bad_bishop_penalty),
                term("Endgame", "Flank majority", endgame_flank_majority_bonus),
                term("Endgame", "King penetration", endgame_king_penetration_bonus),
                term("Tempo", "Tempo", tempo),
            };
            return list;
        }

        struct Score {
            int mg[2] = {0, 0};
            int eg[2] = {0, 0};

            void add(const Score& other) {
                for (int c = White; c <= Black; c++) {
                    mg[c] += other.mg[c];
                    eg[c] += other.eg[c];
                }
            }
        };

        std::string cell(int value) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%7d", value);
            return buf;
        }

        std::string signedCell(int value) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%+7d", value);
            return buf;
        }
    }

    void EvalTrace::print(const Board& board, std::ostream& out) {
        const std::vector<Term>& list = terms();
        const size_t otherIndex = list.size();
        std::vector<Score> scores(list.size() + 1);

        auto sink = [&](const int32_t& parameter, int color, int count) {
            size_t index = otherIndex;
            for (size_t i = 0; i < list.size(); i++) {
                if (&parameter >= list[i].begin && &parameter < list[i].begin + list[i].count) {
                    index = i;
                    break;
                }
            }
            scores[index].mg[color] += unpack_mg(parameter) * count;
            scores[index].eg[color] += unpack_eg(parameter) * count;
        };

        const uint64_t pawns[2] = {board.getPieces(Pawn, White), board.getPieces(Pawn, Black)};
        visitPawnScores(pawns, sink);
        EvalContext ctx = initContext(board);
        visitPieceFeatures(ctx, sink);

        // The board keeps material + PSQT incrementally; split them for the table.
        Score material, psqt;
        for (int c = White; c <= Black; c++) {
            for (int p = Pawn; p <= King; p++) {
                const int count = Bitboard::countBits(board.getPieces(p, c));
                material.mg[c] += PieceValueMG[p] * count;
                material.eg[c] += PieceValueEG[p] * count;
            }
            psqt.mg[c] = board.getEvalState().mg[c] - material.mg[c];
            psqt.eg[c] = board.getEvalState().eg[c] - material.eg[c];
        }

        Score total = material;
        total.add(psqt);
        for (const Score& s : scores) total.add(s);

        // The same arithmetic as Evaluate::evaluate, from the side to move's view.
        const int stm = board.getSideToMove();
        const int phase = std::min(board.getEvalState().phase, 24);
        const int scale = Endgame::scaleFactor(board, phase);
        const int mgStm = total.mg[stm] - total.mg[1 - stm];
        int egWhite = total.eg[White] - total.eg[Black];
        egWhite = egWhite * scale / 128;
        const int egStm = (stm == White) ? egWhite : -egWhite;
        const int finalStm = board.isInsufficientMaterial() ? 0 : (mgStm * phase + egStm * (24 - phase)) / 24;
        const int finalWhite = (stm == White) ? finalStm : -finalStm;

        // Net: a term's White-minus-Black difference blended like the final score.
        auto row = [&](const std::string& label, const Score& s) {
            const int mgDiff = s.mg[White] - s.mg[Black];
            const int egDiff = s.eg[White] - s.eg[Black];
            const double net = (mgDiff * phase + egDiff * scale / 128.0 * (24 - phase)) / 24.0;
            char name[40];
            std::snprintf(name, sizeof(name), "%-26s", label.c_str());
            out << name << cell(s.mg[White]) << cell(s.eg[White]) << "  " << cell(s.mg[Black])
                << cell(s.eg[Black]) << "  " << signedCell(mgDiff) << signedCell(egDiff) << "  "
                << signedCell(static_cast<int>(std::lround(net))) << '\n';
        };
        const std::string rule(26 + 14 + 2 + 14 + 2 + 14 + 2 + 7, '-');

        out << "\nAll terms are in internal units; " << NORMALIZE_TO_PAWN << " make 100 cp.\n"
            << "\nTerm                        White MG     EG   Black MG     EG    Diff MG     EG      Net\n"
            << rule << '\n';
        row("Material", material);
        row("Piece-square tables", psqt);
        for (size_t i = 0; i < list.size(); i++) {
            if (i > 0 && std::strcmp(list[i].group, list[i - 1].group) == 0) continue;
            Score group;
            for (size_t j = i; j < list.size() && std::strcmp(list[j].group, list[i].group) == 0; j++)
                group.add(scores[j]);
            row(list[i].group, group);
            for (size_t j = i; j < list.size() && std::strcmp(list[j].group, list[i].group) == 0; j++) {
                const Score& s = scores[j];
                if (s.mg[White] || s.eg[White] || s.mg[Black] || s.eg[Black])
                    row(std::string("  ") + list[j].name, s);
            }
        }
        const Score& other = scores[otherIndex];
        if (other.mg[White] || other.eg[White] || other.mg[Black] || other.eg[Black])
            row("Other", other);
        out << rule << '\n';
        row("Total", total);

        out << "\nPhase " << phase << "/24 (24 = full middlegame), endgame scale " << scale << "/128\n";
        if (board.isInsufficientMaterial()) out << "Insufficient material: the evaluation is 0.\n";
        out << "Final evaluation: " << std::showpos << toCentipawns(finalWhite) << " cp (" << finalWhite
            << " internal units) from White's view, " << toCentipawns(finalStm) << " cp (" << finalStm
            << ") for the side to move (" << (stm == White ? "White" : "Black") << ")" << std::noshowpos << '\n';

        const int engineEval = Evaluate::evaluate(board);
        if (engineEval != finalStm)
            out << "WARNING: the trace gives " << finalStm << " but Evaluate::evaluate gives " << engineEval
                << "; a term is missing from the trace.\n";
    }
}
