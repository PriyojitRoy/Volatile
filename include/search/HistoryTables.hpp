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

#ifndef VENGINE_SEARCH_HISTORYTABLES_H
#define VENGINE_SEARCH_HISTORYTABLES_H

#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

struct HistoryTables {
    Move killers[MAX_PLY][2];
    int history[2][64][64];
    int captureHistory[6][6][64];
    // Quiet history keyed by the pawn structure: [pawn key slot][side to move][piece][to].
    int pawnHistory[PAWN_HISTORY_SIZE][2][6][64];
    Move counterMoves[12][64];
    Move plyMoves[MAX_PLY];
    // Indexed [side to move][prev piece][prev to][piece][to].
    int contHistory[2][6][64][6][64];  // keyed by the opponent's previous move (ply - 1)
    int contHistory2[2][6][64][6][64]; // keyed by our own previous move (ply - 2)
    int failHighCount[MAX_PLY + 10];
    int pawnCorrHist[2][16384];
    int nonPawnCorrHist[2][16384];
    int minorCorrHist[2][16384];
    int majorCorrHist[2][16384];

    int& pawnEntry(const Board& board, Move move) {
        return pawnHistory[board.getPawnKey() % PAWN_HISTORY_SIZE][board.getSideToMove()]
                          [board.getPieceAt(move.getFrom())][move.getTo()];
    }
    int pawnEntry(const Board& board, Move move) const {
        return const_cast<HistoryTables*>(this)->pawnEntry(board, move);
    }

    int& captureEntry(const Board& board, Move move) {
        const int attacker = board.getPieceAt(move.getFrom());
        const int victim   = move.isEnPassant() ? Pawn : board.getPieceAt(move.getTo());
        return captureHistory[attacker][victim][move.getTo()];
    }
};

} // namespace VEngine

#endif // VENGINE_SEARCH_HISTORYTABLES_H
