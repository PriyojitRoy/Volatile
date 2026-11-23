#include "Support.hpp"

void runEvaluationRegressions() {
    Bitboard::init();
    Board b; b.initZobrist();
    GameHistory history;
    Search search;
    search.isPondering = true;
    Stack stack[MAX_PLY + 10]{};
    Stack* ss = stack + 2;

#ifndef USE_NNUE
    b.parseFen("7k/7r/8/4P3/3K4/8/8/R7 w - - 0 1");
    int white = Evaluate::evaluate(b);
    
    b.parseFen("7k/7r/8/4P3/3K4/8/8/R7 b - - 0 1");
    int black = Evaluate::evaluate(b);
    
    std::cout << "Side-to-move evaluations: " << white << ", " << black << '\n';
    check(white == -black, "endgame score perspective");

    b.parseFen("7k/P7/R7/8/8/8/8/7K w - - 0 1");
    check(scaling(b) > 0, "clear pawn versus lone king gets race bonus");
    
    b.parseFen("R6k/P7/8/8/8/8/8/7K w - - 0 1");
    check(scaling(b) == 0, "blocked pawn gets no race bonus");

    b.parseFen("7k/P7/8/8/8/8/r7/7K w - - 0 1");
    check(scaling(b) == 0, "enemy rook invalidates king-only race rule");
    
    b.parseFen("8/8/4P1k1/8/8/8/8/K7 w - - 0 1");
    check(scaling(b) > 0, "pawn moving first wins boundary race");
    
    b.parseFen("8/8/4P1k1/8/8/8/8/K7 b - - 0 1");
    check(scaling(b) == 0, "king moving first catches boundary pawn");
    
    b.parseFen("7k/8/8/8/8/8/P1P1P1P1/2B4K w - - 0 1");
    int opposite = scaling(b, true);
    b.parseFen("7k/8/8/8/8/8/P1P1P1P1/3B3K w - - 0 1");
    check(opposite - scaling(b, true) == unpack_eg(endgame_bad_bishop_penalty), "white bad bishop matches pawn square colors");
    
    b.parseFen("2b4k/p1p1p1p1/8/8/8/8/8/7K b - - 0 1");
    opposite = scaling(b, true);
    
    b.parseFen("3b3k/p1p1p1p1/8/8/8/8/8/7K b - - 0 1");
    check(scaling(b, true) - opposite == unpack_eg(endgame_bad_bishop_penalty), "black bad bishop matches pawn square colors");
    
    bool drawnScores = true;
    for (const char* fen : {"7k/8/8/8/8/8/8/K1B5 w - - 0 1",
                            "7k/8/8/8/8/8/8/K1N5 b - - 0 1",
                            "7k/8/8/8/8/8/8/K7 w - - 0 1",
                            "2b4k/8/8/8/8/8/8/K4B2 b - - 0 1"}) {
        b.parseFen(fen);
        drawnScores &= b.isInsufficientMaterial() && Evaluate::evaluate(b) == 0 && Evaluate::lazyEvaluate(b) == 0;
    }
    check(drawnScores, "dead material zeros both evaluation phases");
    b.parseFen("7k/8/8/8/8/8/8/K1NN4 w - - 0 1");
    check(!b.isInsufficientMaterial() && Endgame::scaleFactor(b, b.getEvalState().phase) == 16, "two knights are drawish, not dead material");

#endif
}
