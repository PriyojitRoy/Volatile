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

        VEngine::EvalContext ctx{board, board.getOccupancy()[VEngine::Both]};
        for (int c = 0; c < 2; ++c) {
            ctx.kingSq[c] = board.getKingSquare(c);
            for (int p = 0; p < 6; ++p) ctx.pieces[c][p] = board.getPieces(p, c);
        }

        int phase = std::min(24, board.getEvalState().phase);
        return {phase, VEngine::Endgame::scaleFactor(board, phase),
                VEngine::Endgame::fixedBonus(ctx, phase), board.isInsufficientMaterial()};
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
