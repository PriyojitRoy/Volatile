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

#include "eval/hce/PieceFeatures.hpp"
#include "eval/hce/MobilityFeatures.hpp"
#include "eval/hce/PawnFeatures.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/Endgame.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include "eval/hce/Evaluate.hpp"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "eval/hce/PawnTable.hpp"
#include <vector>

namespace VEngine {

    thread_local PawnTable g_pawnTable(2);

    struct EvalEntry {
        uint64_t key;
        int32_t score;
    };

    const int EVAL_HASH_SIZE = 1048576;
    // Per-thread eval cache (Lazy SMP), heap-allocated on first use so threads carry no 16 MB static TLS.
    thread_local std::vector<EvalEntry> evalTable;

#ifdef USE_NNUE
    bool Evaluate::load(const std::string&) { return true; }
    const std::vector<float>& Evaluate::getBiases() { static std::vector<float> v; return v; }
    void Evaluate::computeLayer(float*, float*, float*, float*, int, int, bool) {}
#endif
    // ================================================================
    // Pawn Structure (Cached in PawnTable — pawn-only data)
    // ================================================================
    void Evaluate::evaluatePawnStructure(const Board& board, int32_t& pawnMGDiff, int32_t& pawnEGDiff) {
        int packedScore;
        if (g_pawnTable.probe(board.getPawnKey(), packedScore)) {
            pawnMGDiff = unpack_mg(packedScore);
            pawnEGDiff = unpack_eg(packedScore);
            return;
        }

        int32_t pawnMG[2] = {0, 0};
        int32_t pawnEG[2] = {0, 0};
        uint64_t pawns[2] = { board.getPieces(Pawn, White), board.getPieces(Pawn, Black) };

        auto score = [&](const int32_t& parameter, int color, int count) {
            pawnMG[color] += unpack_mg(parameter) * count;
            pawnEG[color] += unpack_eg(parameter) * count;
        };
        visitPawnScores(pawns, score);

        pawnMGDiff = pawnMG[White] - pawnMG[Black];
        pawnEGDiff = pawnEG[White] - pawnEG[Black];
        g_pawnTable.store(board.getPawnKey(), S(pawnMGDiff, pawnEGDiff));
    }

    int Evaluate::evaluate(const Board& board) {
        if (board.isInsufficientMaterial()) return 0;

        if (evalTable.empty()) evalTable.resize(EVAL_HASH_SIZE);
        uint64_t key = board.getZorbitKey();
        int idx = key % EVAL_HASH_SIZE;
        if (evalTable[idx].key == key) return evalTable[idx].score;

        int32_t mg[2] = { board.getEvalState().mg[White], board.getEvalState().mg[Black] };
        int32_t eg[2] = { board.getEvalState().eg[White], board.getEvalState().eg[Black] };
        int phase = board.getEvalState().phase;
        int32_t pawnMGDiff = 0, pawnEGDiff = 0;
        evaluatePawnStructure(board, pawnMGDiff, pawnEGDiff);

        EvalContext ctx = initContext(board);
        auto score = [&](const int32_t& parameter, int color, int count) {
            mg[color] += unpack_mg(parameter) * count;
            eg[color] += unpack_eg(parameter) * count;
        };
        visitPieceFeatures(ctx, score);

        int stm = board.getSideToMove();
        int32_t mg_score = mg[stm] - mg[1 - stm];
        int32_t eg_score = eg[stm] - eg[1 - stm];
        mg_score += (stm == White) ? pawnMGDiff : -pawnMGDiff;
        eg_score += (stm == White) ? pawnEGDiff : -pawnEGDiff;
        if (phase > 24) phase = 24;
        int32_t eg_phase = 24 - phase;

        // Apply endgame scaling
        // Endgame helpers use White-relative scores
        eg_score = (stm == White) ? eg_score : -eg_score;
        eg_score = eg_score * Endgame::scaleFactor(board, phase) / 128;
        eg_score = (stm == White) ? eg_score : -eg_score;

        int32_t finalScore = (mg_score * phase + eg_score * eg_phase) / 24;
        evalTable[idx].key = key;
        evalTable[idx].score = finalScore;
        return finalScore;
    }

    int Evaluate::lazyEvaluate(const Board& board) {
        if (board.isInsufficientMaterial()) return 0;
        int32_t mg[2] = { board.getEvalState().mg[White], board.getEvalState().mg[Black] };
        int32_t eg[2] = { board.getEvalState().eg[White], board.getEvalState().eg[Black] };
        int phase = board.getEvalState().phase;
        int32_t pawnMGDiff = 0, pawnEGDiff = 0;
        evaluatePawnStructure(board, pawnMGDiff, pawnEGDiff);
        int stm = board.getSideToMove();
        int32_t mg_score = mg[stm] - mg[1 - stm];
        int32_t eg_score = eg[stm] - eg[1 - stm];
        mg_score += (stm == White) ? pawnMGDiff : -pawnMGDiff;
        eg_score += (stm == White) ? pawnEGDiff : -pawnEGDiff;
        if (phase > 24) phase = 24;
        int32_t eg_phase = 24 - phase;
        return (mg_score * phase + eg_score * eg_phase) / 24;
    }
}
