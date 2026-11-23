#include "VolatileEval.h"
#include "RuntimeEval.hpp"
#include "ParameterLayout.hpp"
#include "eval/hce/PieceFeatures.hpp"
#include "eval/hce/PawnFeatures.hpp"
#include <array>
#include <unordered_map>
#include <stdexcept>
#include <limits>

namespace {
    struct TraceLayout {
        std::unordered_map<const int32_t*, size_t> indices;
        std::array<size_t, 6> materialIndices{};
        size_t size = 0;

        void packed(const int32_t& value) {
            if (!indices.emplace(&value, size++).second)
                throw std::logic_error("Duplicate evaluation parameter address");
        }

        void reserved() { ++size; }
        void endgame(const int32_t&) { ++size; }

        void material(int piece, int, int) {
            materialIndices[piece] = size++;
        }
    };

    const TraceLayout& parameterLayout() {
        static const TraceLayout layout = [] {
            TraceLayout result;
            Volatile::visitParameterLayout(result);
            return result;
        }();
        return layout;
    }

    struct TraceSink {
        const TraceLayout& layout;
        coefficients_t& coefficients;

        void add(size_t index, int color, int count) {
            const int value = coefficients[index] + (color == VEngine::White ? count : -count);
            if (value < std::numeric_limits<int16_t>::min() || value > std::numeric_limits<int16_t>::max())
                throw std::overflow_error("Evaluation feature coefficient overflow");
            coefficients[index] = static_cast<int16_t>(value);
        }

        void operator()(const int32_t& parameter, int color, int count) {
            add(layout.indices.at(&parameter), color, count);
        }
    };
}

EvalResult Volatile::VolatileEval::get_fen_eval_result(const std::string& fen) {
    using namespace VEngine;
    const Board& board = runtimeBoard(fen);
    const auto endgame = runtimeEndgame(board);
    const auto& layout = parameterLayout();
    EvalResult result{coefficients_t(layout.size, 0), 0, endgame.scale / 128.0};
    if (endgame.drawn) return result;

    TraceSink sink{layout, result.coefficients};
    for (int color = White; color <= Black; ++color) {
        for (int piece = Pawn; piece <= King; ++piece) {
            uint64_t pieces = board.getPieces(piece, color);
            while (pieces) {
                const int square = Bitboard::getLsb(pieces);
                Bitboard::popLsb(pieces);
                sink(PSQT[piece][color == White ? square ^ 56 : square], color, 1);
                sink.add(layout.materialIndices[piece], color, 1);
            }
        }
    }

    const uint64_t pawns[2] = {board.getPieces(Pawn, White), board.getPieces(Pawn, Black)};
    visitPawnScores(pawns, sink);

    auto context = initContext(board);
    visitPieceFeatures(context, sink);

    static const parameters_t initial = get_initial_parameters();
    result.score = linearScore(result.coefficients, initial, endgame.phase, result.endgame_scale)
                 + endgame.bonus * result.endgame_scale * (24 - endgame.phase) / 24;
    return result;
}

EvalResult Volatile::VolatileEval::get_external_eval_result(const chess::Board& board) {
    return get_fen_eval_result(board.getFen());
}
