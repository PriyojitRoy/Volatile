#include "Support.hpp"

void runMoveGenerationRegressions() {
    Bitboard::init();
    Board b; b.initZobrist();
    GameHistory history;
    Search search;
    search.isPondering = true;
    Stack stack[MAX_PLY + 10]{};
    Stack* ss = stack + 2;

    b.parseFen(StartFen);
    check(perft(b, 4) == 197281, "start position perft 4");
    
    b.parseFen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    check(perft(b, 3) == 97862, "Kiwipete perft 3");
    // Compare staged enumeration with full generation along deterministic legal games.
    std::mt19937 rng(101);
    bool same = true;
    b.parseFen(StartFen);
    for (int n = 0; n < 2000 && same; ++n) {
        MoveList list; MoveGen::generateAllMoves(b, list);
        std::set<uint16_t> expected, actual;
        uint64_t pinned = b.getKingBlockers()[b.getSideToMove()] & b.getOccupancy()[b.getSideToMove()];
        for (int i = 0; i < list.size(); ++i)
            if (b.isLegalFast(list[i], pinned, b.getCheckersBB())) expected.insert(list[i].getData());
        Move hash = list.size() ? list[rng() % list.size()] : Move();
        MovePicker picker(*search.tables, b, hash, 0, ss, false, b.isCheck());
        Move m;
        while ((m = picker.nextMove()).getData()) {
            if (m.isCapture() || m.isPromotion()) same &= picker.seeScore() == see(b, m);
            if (b.isLegalFast(m, pinned, b.getCheckersBB()))
                if (!actual.insert(m.getData()).second) same = false;
        }
        same &= expected == actual;
        if (expected.empty() || n % 100 == 99) { b.parseFen(StartFen); continue; }
        auto it = expected.begin(); std::advance(it, rng() % expected.size());
        history.makeMove(b, Move(*it));
    }
    check(same, "move picker matches legal generator without duplicates (2000 positions)");
}
