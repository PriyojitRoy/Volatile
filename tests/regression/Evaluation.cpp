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

#include "common.h"
#include "Support.hpp"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/GameHistory.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#ifndef USE_NNUE
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "core/MoveGen.hpp"
#include "eval/hce/Endgame.hpp"
#include "eval/hce/Evaluate.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include "eval/hce/PawnFeatures.hpp"
#endif

#ifndef USE_NNUE
// Flip the board vertically and swap colours (including side to move, castling, en passant).
// The side-to-move evaluation of the mirrored position must equal the original.
static std::string mirrorFen(const std::string& fen) {
    std::istringstream in(fen);
    std::string placement, side, castling, ep, half, full;
    in >> placement >> side >> castling >> ep >> half >> full;
    std::vector<std::string> ranks;
    std::stringstream rows(placement);
    for (std::string row; std::getline(rows, row, '/');) {
        for (char& c : row)
            if (std::isalpha(static_cast<unsigned char>(c)))
                c = std::isupper(static_cast<unsigned char>(c)) ? std::tolower(c) : std::toupper(c);
        ranks.insert(ranks.begin(), row);
    }
    std::string out;
    for (size_t i = 0; i < ranks.size(); ++i)
        out += (i ? "/" : "") + ranks[i];
    std::string rights;
    for (char c : std::string("KQkq"))
        for (char r : castling)
            if (r != '-' && (std::isupper(static_cast<unsigned char>(r)) ? std::tolower(r) : std::toupper(r)) == c)
                rights += c;
    if (ep != "-")
        ep[1] = ep[1] == '3' ? '6' : '3';
    return out + (side == "w" ? " b " : " w ") + (rights.empty() ? "-" : rights) + " " + ep + " " + half + " " + full;
}
#endif

void runEvaluationRegressions() {
    Bitboard::init();
    Board b;
    b.initZobrist();
    GameHistory history;
    Search search;
    search.isPondering = true;
    Stack stack[MAX_PLY + 10]{};
    Stack* ss = stack + STACK_OFFSET;

#ifndef USE_NNUE
    b.parseFen("7k/7r/8/4P3/3K4/8/8/R7 w - - 0 1");
    int original = Evaluate::evaluate(b);
    b.parseFen(mirrorFen("7k/7r/8/4P3/3K4/8/8/R7 w - - 0 1"));
    check(original == Evaluate::evaluate(b), "endgame score perspective (mirrored position)");

    // Colour symmetry along random legal games: catches features indexed differently per colour.
    bool symmetric = true;
    std::mt19937 rng(7);
    b.parseFen(StartFen);
    for (int n = 0; n < 4000 && symmetric; ++n) {
        Board mirrored;
        mirrored.parseFen(mirrorFen(b.toFen()));
        if (Evaluate::evaluate(b) != Evaluate::evaluate(mirrored)) {
            std::cout << "asymmetric: " << b.toFen() << '\n';
            symmetric = false;
        }
        MoveList list;
        MoveGen::generateAllMoves(b, list);
        std::vector<Move> legal;
        uint64_t pinned = b.getKingBlockers()[b.getSideToMove()] & b.getOccupancy()[b.getSideToMove()];
        for (int i = 0; i < list.size(); ++i)
            if (b.isLegalFast(list[i], pinned, b.getCheckersBB()))
                legal.push_back(list[i]);
        if (legal.empty() || n % 120 == 119) {
            b.parseFen(StartFen);
            continue;
        }
        history.makeMove(b, legal[rng() % legal.size()]);
    }
    check(symmetric, "evaluation is colour-symmetric (4000 positions)");

    bool roundTrip = true;
    b.parseFen(StartFen);
    for (int n = 0; n < 2000 && roundTrip; ++n) {
        Board copy;
        copy.parseFen(b.toFen());
        roundTrip = copy.getZorbitKey() == b.getZorbitKey() && copy.toFen() == b.toFen();
        MoveList list;
        MoveGen::generateAllMoves(b, list);
        std::vector<Move> legal;
        uint64_t pinned = b.getKingBlockers()[b.getSideToMove()] & b.getOccupancy()[b.getSideToMove()];
        for (int i = 0; i < list.size(); ++i)
            if (b.isLegalFast(list[i], pinned, b.getCheckersBB()))
                legal.push_back(list[i]);
        if (legal.empty() || n % 150 == 149) {
            b.parseFen(StartFen);
            continue;
        }
        history.makeMove(b, legal[rng() % legal.size()]);
    }
    check(roundTrip, "toFen round-trips through parseFen (2000 positions)");

    auto backwardCount = [&](const char* fen, int color, int& index) {
        b.parseFen(fen);
        const uint64_t pawns[2] = {b.getPieces(Pawn, White), b.getPieces(Pawn, Black)};
        int count               = 0;
        visitPawnFeatures(pawns, [&](PawnFeature feature, int idx, int c) {
            if (feature == PawnFeature::Backward && c == color) {
                ++count;
                index = idx;
            }
        });
        return count;
    };
    int backwardIndex = -1;
    // d3 cannot be supported by c4/e4 and its stop square d4 is hit by e5: backward on a half-open file.
    check(backwardCount("4k3/8/8/4p3/2P1P3/3P4/8/4K3 w - - 0 1", White, backwardIndex) == 1 && backwardIndex == 1,
          "backward pawn on a half-open file is detected");
    // With c3 level beside it, d3 can be supported and is not backward.
    check(backwardCount("4k3/8/8/4p3/2P1P3/2PP4/8/4K3 w - - 0 1", White, backwardIndex) == 0,
          "pawn with a level neighbour is not backward");

    auto candidateCount = [&](const char* fen, int color) {
        b.parseFen(fen);
        const uint64_t pawns[2] = {b.getPieces(Pawn, White), b.getPieces(Pawn, Black)};
        int count               = 0;
        visitPawnFeatures(pawns, [&](PawnFeature feature, int, int c) {
            if (feature == PawnFeature::Candidate && c == color)
                ++count;
        });
        return count;
    };
    // c4 has an open file and one helper (b4) against one sentry (b6).
    check(candidateCount("4k3/8/1p6/8/1PP5/8/8/4K3 w - - 0 1", White) >= 1, "pawn majority creates a candidate passer");
    // c4 has no helper against two sentries (b6, d6).
    check(candidateCount("4k3/8/1p1p4/8/2P5/8/8/4K3 w - - 0 1", White) == 0,
          "outnumbered pawn is not a candidate passer");

    b.parseFen("7k/P7/R7/8/8/8/8/7K w - - 0 1");
    check(featureCount(b, unstoppable_passer) > 0, "clear pawn versus lone king gets race bonus");

    b.parseFen("R6k/P7/8/8/8/8/8/7K w - - 0 1");
    check(featureCount(b, unstoppable_passer) == 0, "blocked pawn gets no race bonus");

    b.parseFen("7k/P7/8/8/8/8/r7/7K w - - 0 1");
    check(featureCount(b, unstoppable_passer) == 0, "enemy rook invalidates king-only race rule");

    b.parseFen("8/8/4P1k1/8/8/8/8/K7 w - - 0 1");
    check(featureCount(b, unstoppable_passer) > 0, "pawn moving first wins boundary race");

    b.parseFen("8/8/4P1k1/8/8/8/8/K7 b - - 0 1");
    check(featureCount(b, unstoppable_passer) == 0, "king moving first catches boundary pawn");

    b.parseFen("7k/8/8/8/8/8/P1P1P1P1/2B4K w - - 0 1");
    int opposite = featureCount(b, endgame_bad_bishop_penalty);
    b.parseFen("7k/8/8/8/8/8/P1P1P1P1/3B3K w - - 0 1");
    check(opposite == 0 && featureCount(b, endgame_bad_bishop_penalty) == -1,
          "white bad bishop matches pawn square colors");

    b.parseFen("2b4k/p1p1p1p1/8/8/8/8/8/7K b - - 0 1");
    opposite = featureCount(b, endgame_bad_bishop_penalty);

    b.parseFen("3b3k/p1p1p1p1/8/8/8/8/8/7K b - - 0 1");
    check(opposite == 0 && featureCount(b, endgame_bad_bishop_penalty) == 1,
          "black bad bishop matches pawn square colors");

    bool drawnScores = true;
    for (const char* fen : {"7k/8/8/8/8/8/8/K1B5 w - - 0 1", "7k/8/8/8/8/8/8/K1N5 b - - 0 1",
                            "7k/8/8/8/8/8/8/K7 w - - 0 1", "2b4k/8/8/8/8/8/8/K4B2 b - - 0 1"}) {
        b.parseFen(fen);
        drawnScores &= b.isInsufficientMaterial() && Evaluate::evaluate(b) == 0 && Evaluate::lazyEvaluate(b) == 0;
    }
    check(drawnScores, "dead material zeros both evaluation phases");
    b.parseFen("7k/8/8/8/8/8/8/K1NN4 w - - 0 1");
    check(!b.isInsufficientMaterial() && Endgame::scaleFactor(b, b.getEvalState().phase) == 16,
          "two knights are drawish, not dead material");

    b.parseFen("r5k1/5pp1/8/8/8/8/5PPP/4R1K1 w - - 0 1");
    check(Endgame::scaleFactor(b, b.getEvalState().phase) == 64, "rook ending, extra pawn on one flank is drawish");
    b.parseFen("8/8/3pk3/8/b7/8/2R5/4K3 w - - 0 1");
    check(Endgame::scaleFactor(b, b.getEvalState().phase) == 8,
          "rook versus bishop and pawn, no pawns for the stronger side");
    b.parseFen("6k1/5ppp/8/8/8/8/2B2PPP/6K1 w - - 0 1");
    check(Endgame::scaleFactor(b, b.getEvalState().phase) == 114,
          "stronger side with three pawns is scaled by pawn count");
    b.parseFen("r5k1/1b3ppp/8/8/8/8/3B1PPP/R5K1 w - - 0 1");
    check(Endgame::scaleFactor(b, b.getEvalState().phase) == 80, "opposite bishops with rooks are drawish");

#endif
}
