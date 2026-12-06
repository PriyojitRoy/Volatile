/*
 * SPDX-License-Identifier: MIT
 *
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

#include "RuntimeEval.hpp"
#include "core/Board.hpp"
#include "eval/hce/Evaluate.hpp"
#undef S
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <unordered_map>

int main() {
    std::ifstream file(std::string(TUNE_DIR) + "/input_params.yml");
    std::unordered_map<std::string, size_t> indices;
    std::string name;
    int mg, eg;
    while (file >> name >> mg >> eg) indices[name] = indices.size();
    if (indices.empty()) return 1;
    int failures = 0;
    auto check = [&](const std::string& fen, const std::string& parameter, int expected) {
        auto result = Volatile::VolatileEval::get_fen_eval_result(fen);
        bool ok = result.coefficients.size() == indices.size()
            && indices.count(parameter)
            && result.coefficients[indices.at(parameter)] == expected;
        std::cout << (ok ? "PASS " : "FAIL ") << parameter << '\n';
        failures += !ok;
    };
    check("7k/8/8/8/3K4/8/P7/8 w - - 0 1", "mobilities_4_8", 1);
    check("7k/8/8/8/3K4/8/P7/8 w - - 0 1", "mobilities_4_3", -1);
    check("7k/8/8/4N3/3P4/8/8/K7 w - - 0 1", "knight_outpost", 2);
    check("7k/8/8/4N3/3P4/8/8/K7 w - - 0 1", "knight_outpost_true", 0);
    check("7k/8/8/8/8/8/P1P1P1P1/2B4K w - - 0 1", "endgame_bad_bishop_penalty", 0);
    auto initial = Volatile::VolatileEval::get_initial_parameters();
    auto deployed = Volatile::deployedParameters();
    VEngine::Board runtime;
    double worst = 0;
    int positions = 0;
    auto parity = [&](const std::string& fen) {
        auto result = Volatile::VolatileEval::get_fen_eval_result(fen);
        auto endgame = Volatile::runtimeEndgame(fen);
        double additional = result.score - Volatile::linearScore(result.coefficients, initial,
                                                                 endgame.phase, result.endgame_scale);
        double predicted = additional + Volatile::linearScore(result.coefficients, deployed,
                                                               endgame.phase, result.endgame_scale);
        runtime.parseFen(fen);
        int expected = VEngine::Evaluate::evaluate(runtime) * (runtime.getSideToMove() == VEngine::White ? 1 : -1);
        double error = std::abs(predicted - expected);
        worst = std::max(worst, error);
        ++positions;
        if (error >= 2.0) {
            if (failures < 10) std::cout << "FAIL parity " << predicted << " != " << expected << " " << fen << '\n';
            ++failures;
        }
    };
    for (const char* fen : {
        "7k/8/8/8/8/8/P1P1P1P1/2B4K w - - 0 1",
        "7k/8/8/8/8/8/P1P1P1P1/3B3K w - - 0 1",
        "7k/8/8/8/8/8/8/K1B5 w - - 0 1",
        "7k/8/8/8/8/8/8/K1NN4 b - - 0 1",
        "7k/8/8/8/8/8/p7/K1B5 w - - 0 1",
        "7k/P7/8/8/8/8/8/K7 w - - 0 1",
        "7k/P7/8/8/8/8/8/K7 b - - 0 1",
        "2b4k/5p2/8/8/8/8/2P5/2B4K w - - 0 1",
        "2b4k/5p2/8/8/8/8/2P5/2B4K b - - 0 1",
        "4k3/8/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1"
    }) parity(fen);

    chess::Board board;
    std::mt19937 rng(117);

    for (int n = 0; n < 3000; ++n) {
        parity(board.getFen());
        chess::Movelist moves;
        chess::movegen::legalmoves(moves, board);
        if (moves.empty() || n % 150 == 149) board.setFen(chess::constants::STARTPOS);
        else board.makeMove(moves[rng() % moves.size()]);
    }
    std::cout << (failures ? "FAIL " : "PASS ") << positions << " evaluator parity positions; maximum rounding difference " << worst << '\n';
    return failures ? 1 : 0;
}
