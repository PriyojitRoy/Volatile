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
#include "core/Constants.hpp"
#include "core/GameHistory.hpp"
#include "core/MoveGen.hpp"
#include "search/MovePicker.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/See.hpp"

void runMoveGenerationRegressions() {
    Bitboard::init();
    Board b;
    b.initZobrist();
    GameHistory history;
    Search search;
    search.isPondering = true;
    Stack stack[MAX_PLY + 10]{};
    Stack* ss = stack + STACK_OFFSET;

    b.parseFen(StartFen);
    check(perft(b, 4) == 197281, "start position perft 4");

    b.parseFen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    check(perft(b, 3) == 97862, "Kiwipete perft 3");
    // Compare staged enumeration with full generation along deterministic legal games.
    std::mt19937 rng(101);
    bool same = true;
    b.parseFen(StartFen);
    for (int n = 0; n < 2000 && same; ++n) {
        MoveList list;
        MoveGen::generateAllMoves(b, list);
        std::set<uint16_t> expected, actual;
        uint64_t pinned = b.getKingBlockers()[b.getSideToMove()] & b.getOccupancy()[b.getSideToMove()];
        for (int i = 0; i < list.size(); ++i)
            if (b.isLegalFast(list[i], pinned, b.getCheckersBB()))
                expected.insert(list[i].getData());
        Move hash = list.size() ? list[rng() % list.size()] : Move();
        MovePicker picker(*search.tables, b, hash, 0, ss, false, b.isCheck());
        Move m;
        while ((m = picker.nextMove()).getData()) {
            if (m.isCapture() || m.isPromotion())
                same &= picker.seeScore() == see(b, m);
            if (b.isLegalFast(m, pinned, b.getCheckersBB()))
                if (!actual.insert(m.getData()).second)
                    same = false;
        }
        same &= expected == actual;
        if (expected.empty() || n % 100 == 99) {
            b.parseFen(StartFen);
            continue;
        }
        auto it = expected.begin();
        std::advance(it, rng() % expected.size());
        history.makeMove(b, Move(*it));
    }
    check(same, "move picker matches legal generator without duplicates (2000 positions)");

    // givesCheck must agree exactly with make + isCheck, including castling and en passant.
    bool exact  = true;
    int checked = 0;
    b.parseFen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    for (int n = 0; n < 3000 && exact; ++n) {
        MoveList list;
        MoveGen::generateAllMoves(b, list);
        uint64_t pinned = b.getKingBlockers()[b.getSideToMove()] & b.getOccupancy()[b.getSideToMove()];
        std::vector<Move> legal;
        for (int i = 0; i < list.size(); ++i) {
            Move m = list[i];
            if (!b.isLegalFast(m, pinned, b.getCheckersBB()))
                continue;
            legal.push_back(m);
            const bool predicted = b.givesCheck(m);
            GameState st;
            b.makeMove(m, st);
            const bool actual = b.isCheck();
            b.unmakeMove(m);
            if (actual != predicted)
                exact = false;
            checked += actual;
        }
        if (legal.empty() || n % 150 == 149) {
            b.parseFen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
            continue;
        }
        history.makeMove(b, legal[rng() % legal.size()]);
    }
    check(exact && checked > 100, "givesCheck matches make/isCheck (3000 positions)");
}
