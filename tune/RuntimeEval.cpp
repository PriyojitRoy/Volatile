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
#include "core/Bitboard.hpp"
#include "eval/hce/Endgame.hpp"
#include <algorithm>
#include <mutex>
#include <stdexcept>

namespace Volatile {
    const VEngine::Board& runtimeBoard(const std::string& fen) {

        static std::once_flag initialized;
        std::call_once(initialized, [] {
            VEngine::Bitboard::init();
            VEngine::Board board;
            board.initZobrist();
        });

        thread_local VEngine::Board board;
        board.parseFen(fen);
        return board;
    }

    RuntimeEndgame runtimeEndgame(const VEngine::Board& board) {

        int phase = std::min(24, board.getEvalState().phase);
        return {phase, VEngine::Endgame::scaleFactor(board, phase), board.isInsufficientMaterial()};
    }

    RuntimeEndgame runtimeEndgame(const std::string& fen) {
        return runtimeEndgame(runtimeBoard(fen));
    }

    tune_t linearScore(const coefficients_t& coefficients, const parameters_t& parameters, int phase, tune_t endgameScale) {

        if (coefficients.size() != parameters.size()) throw std::runtime_error("Evaluation parameter count mismatch");

        tune_t mg = 0, eg = 0;
        for (size_t i = 0; i < parameters.size(); ++i) {
            mg += coefficients[i] * parameters[i][0];
            eg += coefficients[i] * parameters[i][1];
        }
        return (mg * phase + eg * endgameScale * (24 - phase)) / 24;
    }
}
