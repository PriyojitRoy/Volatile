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

#include "tools/Bench.hpp"
#include "core/Board.hpp"
#include "search/Search.hpp"
#include <chrono>
#include <limits>
#include <memory>

namespace VEngine::Bench {

    // Openings, middlegames and endgames, including the standard perft test positions.
    // Every position has several legal moves, so none is skipped as a forced move.
    static const char* const POSITIONS[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "r2q1rk1/pP1p2pp/Q4n2/bbp1p3/Np6/1B3NBn/pPPP1PPP/R3K2R b KQ - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        "r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4",
        "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/3P1N2/PPP2PPP/RNBQK2R w KQkq - 1 5",
        "rnbqkb1r/pp2pppp/3p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R b KQkq - 2 5",
        "rnbqkbnr/ppp1pppp/8/3p4/2PP4/8/PP2PPPP/RNBQKBNR b KQkq - 0 2",
        "r1bq1rk1/pp2ppbp/2np1np1/8/3NP3/2N1BP2/PPPQ2PP/R3KB1R w KQ - 3 9",
        "r1bqr1k1/pp3pbp/2pp1np1/4p3/2PPP3/2N1BP2/PP1QN1PP/R3KB1R w KQ - 0 10",
        "r1b1k2r/ppppnppp/2n2q2/2b5/3NP3/2P1B3/PP3PPP/RN1QKB1R w KQkq - 0 7",
        "r4rk1/pp2qppp/2n1pn2/3p4/2PP4/2N1PN2/PP3PPP/R2QR1K1 w - - 0 12",
        "3r1rk1/p4ppp/1pq1pn2/2b5/2P5/P1N1PN2/1PQ2PPP/R4RK1 w - - 0 16",
        "2r2rk1/pp3ppp/2n1b3/q2pP3/3P4/P1PB1N2/2Q2PPP/R4RK1 b - - 0 17",
        "5rk1/1b3p1p/pp3p2/3n1N2/1P6/P1qB1PP1/3Q3P/4R1K1 w - - 0 25",
        "2r3k1/5pp1/p3p2p/1p1nP3/3P4/P4N1P/1P3PP1/2R3K1 b - - 0 30",
        "1k6/1pp5/p7/8/8/8/5PPP/3R2K1 w - - 0 30",
        "8/5pk1/6p1/1p1p3p/1P1P3P/5PP1/5K2/8 w - - 0 45",
        "6k1/5p2/6p1/8/7p/8/6PP/6K1 b - - 0 40",
        "8/8/1P2K3/8/2n5/1q6/8/5k2 b - - 0 1",
        "8/8/4k3/3p4/3P4/4K3/8/8 w - - 0 1",
        "8/8/8/5k2/8/8/2KR4/8 w - - 0 1",
        "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1",
    };

    uint64_t run(int depth, std::ostream& out) {
        constexpr int NO_TIME_LIMIT = std::numeric_limits<int>::max() / 2;
        uint64_t totalNodes = 0;
        std::chrono::nanoseconds totalTime{0};
        int index = 0;

        for (const char* fen : POSITIONS) {
            Board board;
            board.parseFen(fen);
            // A fresh search per position keeps each count independent of the positions before it.
            auto search = std::make_unique<Search>();

            const auto start = std::chrono::steady_clock::now();
            const Move best = search->getBestMove(board, NO_TIME_LIMIT, NO_TIME_LIMIT, depth);
            totalTime += std::chrono::steady_clock::now() - start;
            totalNodes += search->nodesSearched;

            out << "Position " << ++index << ": bestmove " << best.toString()
                << ", " << search->nodesSearched << " nodes\n";
        }

        const double seconds = std::chrono::duration<double>(totalTime).count();
        const uint64_t nps = seconds > 0 ? static_cast<uint64_t>(totalNodes / seconds) : 0;
        out << "\n" << totalNodes << " nodes " << nps << " nps" << std::endl;
        return totalNodes;
    }
}
