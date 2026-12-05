#ifndef VENGINE_SEARCH_HISTORYTABLES_H
#define VENGINE_SEARCH_HISTORYTABLES_H

#include "core/Move.hpp"
#include "core/Board.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

struct HistoryTables {
    Move killers[MAX_PLY][2];
    int history[2][64][64];
    int captureHistory[6][6][64];
    Move counterMoves[12][64];
    Move plyMoves[MAX_PLY];
    // Indexed [side to move][prev piece][prev to][piece][to].
    int contHistory[2][6][64][6][64];   // keyed by the opponent's previous move (ply - 1)
    int contHistory2[2][6][64][6][64];  // keyed by our own previous move (ply - 2)
    int failHighCount[MAX_PLY+10];
    int pawnCorrHist[2][16384];
    int nonPawnCorrHist[2][16384];
    int minorCorrHist[2][16384];
    int majorCorrHist[2][16384];

    int& captureEntry(const Board& board, Move move) {
        const int attacker = board.getPieceAt(move.getFrom());
        const int victim = move.isEnPassant() ? Pawn : board.getPieceAt(move.getTo());
        return captureHistory[attacker][victim][move.getTo()];
    }

};

}

#endif // VENGINE_SEARCH_HISTORYTABLES_H
