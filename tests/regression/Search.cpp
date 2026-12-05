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
    
    // WAC 1 after 1.Qg6 fxg6: Nxg6 is mate although it only captures a pawn while a queen down.
    // Any qsearch pruning (delta pruning was tried and reverted) must keep such captures.
    search.tt.clear();
    b.parseFen("2rr3k/pp4p1/1nnqbNpp/3pN3/2pP4/2P5/PPB4P/R4RK1 w - - 0 2");
    check(search.quiescence(b, 0, 1, 1, ss) >= 1, "qsearch keeps a mating pawn capture");
    // Hopelessly behind (static eval about -4300 against alpha 1000): the mate must still be found.
    search.tt.clear();
    check(search.quiescence(b, 1000, 1001, 1, ss) >= 1001, "qsearch finds a mating capture even when far behind");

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
    
    TimeManager changed{100, 1000, 100};
    changed.update(8, 70, 100, true, 0);
    check(changed.optTime == (int)(100 * TM_CRISIS_MULT), "time manager responds to best-move changes");

    TimeManager dominant{100, 1000, 100};
    dominant.update(11, 100, 100, false, 0);
    check(dominant.optTime == (int)(100 * TM_EARLY_EXIT_REDUCTION), "time manager responds to dominant root move");

    TimeManager split{100, 1000, 100};
    split.update(8, 0, 100, false, 0);
    check(split.optTime == (int)(100 * TM_STABLE_EXTENSION), "time manager extends split root search");

    TimeManager twice{100, 1000, 100};
    twice.update(8, 70, 100, true, 0);
    twice.update(8, 70, 100, true, 0);
    check(twice.optTime > (int)(100 * TM_CRISIS_MULT), "best-move instability accumulates across iterations");

    TimeManager stale{100, 1000, 100};
    stale.update(8, 70, 100, true, 0);
    for (int i = 0; i < 8; ++i) stale.update(8, 65, 100, false, 0);
    check(stale.optTime == 100, "time manager clears stale adjustments");

    TimeManager falling{100, 1000, 100};
    falling.update(8, 65, 100, false, 100);
    falling.update(8, 65, 100, false, 0);
    TimeManager rising{100, 1000, 100};
    rising.update(8, 65, 100, false, 0);
    rising.update(8, 65, 100, false, 100);
    check(falling.optTime > 100 && rising.optTime < 100
          && rising.optTime >= (int)(100 * TM_FALLING_EVAL_MIN), "falling eval extends time, rising eval shortens it");

    TimeManager capped{100, 1000, 100};
    capped.update(8, 70, 100, true, 0);
    capped.update(8, 0, 100, true, 300);
    capped.update(8, 0, 100, true, 0);   // split root + repeated changes + falling eval
    check(capped.optTime == (int)(100 * TM_MAX_FACTOR), "combined time factors are capped at TM_MAX_FACTOR");

    TimeLimits longGame; longGame.wtime = 60000; longGame.winc = 600;
    TimeManager clock; clock.init(longGame, White, 21);
    clock.bestMoveChanges = 0;
    clock.update(8, 70, 100, true, 0);
    clock.update(8, 0, 100, true, 400);
    clock.update(8, 0, 100, true, 0);
    check(clock.optTime <= std::max(clock.baseOpt, (int)((60000 - 50) * TM_SOFT_CAP_FRACTION)),
          "one move's soft time stays within TM_SOFT_CAP_FRACTION of the clock");

    TimeLimits overhead; overhead.wtime = 10000; overhead.moveOverhead = 2000;
    TimeLimits standard; standard.wtime = 10000;
    TimeManager big; big.init(overhead, White, 40);
    TimeManager normal; normal.init(standard, White, 40);
    check(big.maxTime < normal.maxTime, "Move Overhead reduces the time budget");

    TimeManager tiny{1, 2, 1};
    tiny.update(11, 100, 100, false, 0);
    check(tiny.optTime >= 1 && tiny.optTime <= tiny.maxTime, "adaptive time respects tiny budgets");
    
    b.parseFen(StartFen);
    search.getBestMove(b, 100000, 100000, 3);

    // Lazy SMP: helpers share the TT and must not disturb the main thread's result.
    {
        Search smp;
        smp.setThreads(3);
        Board wac; wac.parseFen("2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - 0 1");
        // Depth 16, not 12: one thread first sees the mate at exactly depth 12, and Lazy SMP is
        // nondeterministic, so a borderline depth made this test flaky (2 misses in 30 runs).
        Move best = smp.getBestMove(wac, 100000, 100000, 16);
        check(smp.threadCount() == 3 && best == Move(SqG3, SqG6, Quiet), "three-thread search finds WAC 1 mate (Qg6)");
        smp.setThreads(1);
        check(smp.threadCount() == 1, "thread count can be reduced again");
    }
    uint64_t accounted = 0;
    for (uint64_t count : search.rootMoveNodes) accounted += count;
    check(accounted > 0 && accounted == search.rootTotalNodes, "search records root move node distribution");

}
