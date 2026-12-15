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

#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

// Squares attacked by the side not to move, gathered by attacker type: `pawns` holds the
// squares its pawns attack, `minors` adds its knights and bishops, `rooks` adds its rooks,
// and `all` adds its queens and king.
struct Threats {
    uint64_t pawns = 0, minors = 0, rooks = 0, all = 0;
};

inline Threats threatenedSquares(const Board& board) {
    const int them     = board.getSideToMove() ^ 1;
    const uint64_t occ = board.getOccupancy()[Both];
    Threats t;
    t.pawns  = Bitboard::getPawnAttacksBB(board.getPieces(Pawn, them), them);
    t.minors = t.pawns;
    for (uint64_t bb = board.getPieces(Knight, them); bb; Bitboard::popLsb(bb))
        t.minors |= Bitboard::getKnightAttacks(Bitboard::getLsb(bb));
    for (uint64_t bb = board.getPieces(Bishop, them); bb; Bitboard::popLsb(bb))
        t.minors |= Bitboard::getBishopAttacks(Bitboard::getLsb(bb), occ);
    t.rooks = t.minors;
    for (uint64_t bb = board.getPieces(Rook, them); bb; Bitboard::popLsb(bb))
        t.rooks |= Bitboard::getRookAttacks(Bitboard::getLsb(bb), occ);
    t.all = t.rooks;
    for (uint64_t bb = board.getPieces(Queen, them); bb; Bitboard::popLsb(bb))
        t.all |= Bitboard::getQueenAttacks(Bitboard::getLsb(bb), occ);
    for (uint64_t bb = board.getPieces(King, them); bb; Bitboard::popLsb(bb))
        t.all |= Bitboard::getKingAttacks(Bitboard::getLsb(bb));
    return t;
}

struct HistoryTables {
    Move killers[MAX_PLY][2];
    // Butterfly history, indexed [side to move][from attacked][to attacked][from][to], where
    // "attacked" means the opponent attacks that square, so moving a piece out of (or into)
    // danger learns its own score.
    int history[2][2][2][64][64];
    int captureHistory[6][6][64];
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

    int& quietEntry(int stm, uint64_t threats, Move move) {
        const int from = move.getFrom(), to = move.getTo();
        return history[stm][(threats >> from) & 1][(threats >> to) & 1][from][to];
    }
    int quietEntry(int stm, uint64_t threats, Move move) const {
        return const_cast<HistoryTables*>(this)->quietEntry(stm, threats, move);
    }

    int& captureEntry(const Board& board, Move move) {
        const int attacker = board.getPieceAt(move.getFrom());
        const int victim   = move.isEnPassant() ? Pawn : board.getPieceAt(move.getTo());
        return captureHistory[attacker][victim][move.getTo()];
    }
};

} // namespace VEngine

#endif // VENGINE_SEARCH_HISTORYTABLES_H
