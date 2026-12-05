#include "Support.hpp"

void runSearchRegressions(int argc, char** argv) {
    Bitboard::init();
    Board b; b.initZobrist();
    GameHistory history;
    Search search;
    search.isPondering = true;
    Stack stack[MAX_PLY + 10]{};
    Stack* ss = stack + 2;

    b.parseFen("7k/P7/8/8/8/8/8/7K w - - 0 1");
    check(see(b, Move(48, 56, PromotionQueen)) == 800, "SEE quiet queen promotion");
    b.parseFen("7k/8/8/3pP3/8/8/8/3r3K w - d6 0 1");
    check(see(b, Move(36, 43, EpCapture)) == 0, "SEE en passant opens rook recapture");
    b.parseFen("4k3/4p3/8/8/8/8/4R3/K3R3 w - - 0 1");
    check(see(b, Move(12, 52, Capture)) == 100, "SEE rejects defended king recapture");

    TranspositionTable small(1);
    // Keys that share one 4-entry cluster, found through the table's own index function.
    std::vector<uint64_t> same;
    for (uint64_t k = 123; same.size() < 6; k += 0x9E3779B97F4A7C15ULL)
        if (same.empty() || small.bucketIndex(k) == small.bucketIndex(same[0])) same.push_back(k);
    TTEntry entry{};

    small.store(same[0], Move(1, 18), 12, 1, TT_EXACT);
    small.store(same[1], Move(), 0, 2, TT_EXACT);
    check(small.probe(same[1], entry) && entry.move.getData() == 0, "TT collision does not inherit another key's move");
    check(small.probe(same[0], entry) && entry.move == Move(1, 18), "TT cluster keeps both colliding keys");

    small.clear();
    for (int i = 0; i < 4; ++i) small.store(same[i], Move(1, 18), 12, i == 3 ? 1 : 12 - i, TT_EXACT);
    small.store(same[4], Move(2, 19), 5, 5, TT_EXACT);
    check(!small.probe(same[3], entry), "TT full cluster replaces its shallowest entry");
    check(small.probe(same[0], entry) && small.probe(same[1], entry) && small.probe(same[2], entry),
          "TT protects deep entries in current generation");
    check(small.probe(same[4], entry) && entry.depth == 5, "TT stores the new entry in a full cluster");

    small.clear();
    for (int i = 0; i < 4; ++i) small.store(same[i], Move(1, 18), 12, 12, TT_EXACT);
    small.newSearch();
    for (int i = 0; i < 3; ++i) small.probe(same[i], entry);   // refresh all but same[3]
    small.store(same[4], Move(2, 19), 5, 1, TT_EXACT);
    check(!small.probe(same[3], entry), "TT replaces stale deep entries");
    check(small.probe(same[0], entry) && small.probe(same[1], entry) && small.probe(same[2], entry),
          "TT probing refreshes generation");

    small.clear();
    small.store(same[0], Move(1, 18), 12, 12, TT_EXACT);
    small.store(same[0], Move(), 7, 3, TT_UPPERBOUND);
    check(small.probe(same[0], entry) && entry.depth == 12, "TT keeps a much deeper result for the same key");

    check(scoreFromTT(scoreToTT(MATE_SCORE - 7, 5), 5) == MATE_SCORE - 7 &&
          scoreToTT(MATE_SCORE - 7, 5) == MATE_SCORE - 2, "TT mate scores are stored relative to the node");
    check(scoreFromTT(scoreToTT(-TB_WIN_SCORE + 9, 4), 6) == -TB_WIN_SCORE + 11 &&
          scoreToTT(123, 9) == 123, "TT tablebase scores are node-relative, normal scores unchanged");

    search.tt.clear();
    b.parseFen(StartFen);
    ss->excludedMove = Move(12, 28, DoublePawnPush);
    search.negamax(b, 1, -INF, INF, 0, ss, true);
    check(!search.tt.probe(b.getZorbitKey(), entry), "excluded search does not write normal TT entry");
    
    ss->excludedMove = Move();
    search.tt.clear();
    b.parseFen("7k/8/8/8/8/8/NN6/K7 w - - 0 1");
    search.nodesSearched = 0;
    search.negamax(b, 1, 20000, 20001, 1, ss, false);
    check(search.nodesSearched > 1, "pruning searches at least one legal move");
    
    b.parseFen("7k/7q/8/8/8/8/R7/K7 w - - 100 1");
    check(search.quiescence(b, -INF, INF, 1, ss) == 0, "quiescence fifty-move draw");
    search.nodesSearched = 0;
    b.parseFen(StartFen);
    search.quiescence(b, -INF, INF, MAX_PLY - 1, ss);
    check(search.nodesSearched == 0, "quiescence respects stack bound before expansion");
    
    search.nodesSearched = 0; search.maxNodesLimit = 1;
    search.quiescence(b, -INF, INF, 0, ss);
    check(search.stopSearch, "quiescence honors node limit");
    
    search.stopSearch = false; search.maxNodesLimit = 0;
    b.parseFen("7k/5K2/5NN1/8/8/8/8/8 b - - 0 1");
    check(search.quiescence(b, -INF, INF, 1, ss) == -MATE_SCORE + 1, "two-knight checkmate is not adjudicated drawn");

    bool pawnMasks = true;
    for (int c = 0; c < 2; ++c) for (int sq = 0; sq < 64; ++sq) {
        uint64_t expected = 0;
        int rank = sq / 8 + (c == White ? 1 : -1);
        for (int df : {-1, 1}) {
            int file = sq % 8 + df;
            if (rank >= 0 && rank < 8 && file >= 0 && file < 8)
                expected |= 1ULL << (rank * 8 + file);
        }
        pawnMasks &= Bitboard::getPawnAttacksBB(1ULL << sq, c) == expected;
    }
    check(pawnMasks, "pawn attack masks match board geometry on all squares");
    if (argc > 1) {
        Tablebase::init(argv[1]);
        check(Tablebase::isLoaded(), "tablebases loaded");
       
        b.parseFen("7k/8/5KQ1/8/8/8/8/8 w - - 0 1");
        int score = 0;
        Move m = Tablebase::probeRoot(b, score);
        check(m.getData() != 0 && score > 0, "tablebase root win score");
       
        b.parseFen("7k/8/8/5KQ1/8/8/8/8 b - - 0 1");
        m = Tablebase::probeRoot(b, score);
        check(m.getData() != 0 && score < 0, "tablebase root loss score");
       
        b.parseFen("4k3/8/8/8/8/8/8/4K2R w K - 0 1");
        check(!Tablebase::probeWDL(b, score), "tablebase rejects castling rights");
    }
    bool budgets = true;
    for (int ms = 1; ms <= 1000; ++ms) {
        TimeLimits limits; limits.wtime = ms;
        TimeManager tm; tm.init(limits, White, 40);
        budgets &= tm.optTime >= 1 && tm.maxTime >= tm.optTime && tm.maxTime <= ms;
    }
    check(budgets, "time budgets stay within remaining clock");
    
    TimeManager dynamic{100, 1000, 100};
    dynamic.update(8, 70, 100, true);
    check(dynamic.optTime == (int)(100 * TM_CRISIS_MULT), "time manager responds to best-move changes");
    
    dynamic.update(11, 100, 100, false);
    check(dynamic.optTime == (int)(100 * TM_EARLY_EXIT_REDUCTION), "time manager responds to dominant root move");
    
    dynamic.update(8, 0, 100, false);
    check(dynamic.optTime == (int)(100 * TM_STABLE_EXTENSION), "time manager extends split root search");
    
    dynamic.update(8, 65, 100, false);
    check(dynamic.optTime == 100, "time manager clears stale adjustments");
    
    TimeManager tiny{1, 2, 1};
    tiny.update(11, 100, 100, false);
    check(tiny.optTime >= 1 && tiny.optTime <= tiny.maxTime, "adaptive time respects tiny budgets");
    
    b.parseFen(StartFen);
    search.getBestMove(b, 100000, 100000, 3);
    uint64_t accounted = 0;
    for (uint64_t count : search.rootMoveNodes) accounted += count;
    check(accounted > 0 && accounted == search.rootTotalNodes, "search records root move node distribution");

}
