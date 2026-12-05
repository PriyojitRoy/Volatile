#ifndef VENGINE_TESTS_REGRESSION_SUPPORT_H
#define VENGINE_TESTS_REGRESSION_SUPPORT_H

#include "core/GameHistory.hpp"
#include "core/Board.hpp"
#include "core/Bitboard.hpp"
#include "core/MoveGen.hpp"
#include "search/Search.hpp"
#include "search/MovePicker.hpp"
#include "search/See.hpp"
#include "search/TimeManager.hpp"
#include "search/TimeManagerConstants.hpp"
#include "search/Tablebase.hpp"
#ifndef USE_NNUE
#include "eval/hce/Evaluate.hpp"
#include "eval/hce/Endgame.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#endif
#include <iostream>
#include <set>
#include <random>
#include <vector>

using namespace VEngine;
inline int failures = 0;
static void check(bool ok, const char* name) {
    std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
    failures += !ok;
}
static uint64_t perft(Board& b, int depth) {

    if (!depth) return 1;
    MoveList list; MoveGen::generateAllMoves(b, list);
    uint64_t count = 0;
    for (int i = 0; i < list.size(); ++i) {
        Move m = list[i];
        if (!b.isLegalFast(m, b.getKingBlockers()[b.getSideToMove()] & b.getOccupancy()[b.getSideToMove()], b.getCheckersBB())) continue;
        GameState st; b.makeMove(m, st);
        count += perft(b, depth - 1);
        b.unmakeMove(m);
    }
    return count;
}
#ifndef USE_NNUE
static int scaling(Board& b, bool fixed = false) {

    EvalContext ctx{b, b.getOccupancy()[Both]};
    for (int c = 0; c < 2; ++c) {
        ctx.kingSq[c] = b.getKingSquare(c);
        for (int p = 0; p < 6; ++p) ctx.pieces[c][p] = b.getPieces(p, c);
    }
    return fixed ? Endgame::fixedBonus(ctx, b.getEvalState().phase) : Endgame::applyEndgameScaling(ctx, 0, b.getEvalState().phase);
}
#endif

void runEvaluationRegressions();
void runSearchRegressions(int argc, char** argv);
void runMoveGenerationRegressions();

#endif // VENGINE_TESTS_REGRESSION_SUPPORT_H
