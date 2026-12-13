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

#include "search/See.hpp"

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"

namespace VEngine {
    int see(const Board& board, Move move) {

        const auto& values = SEE_VALUES;
       
        int from = move.getFrom(), to = move.getTo();
        int occupant = board.getPieceAt(from);
        int gain[32] = {};
        int depth = 0;
        
        gain[0] = move.isEnPassant() ? values[Pawn] : values[board.getPieceAt(to)];
        
        if (move.isPromotion()) {
            occupant = (move.getFlags() & 3) + Knight;
            gain[0] += values[occupant] - values[Pawn];
        }
        uint64_t occ = board.getOccupancy()[Both] & ~(1ULL << from);
        
        if (move.isEnPassant())
            occ &= ~(1ULL << (to + (board.getSideToMove() == White ? -8 : 8)));
        occ |= 1ULL << to;
        
        int stm = 1 - board.getSideToMove();
        
        while (depth < 31) {
            uint64_t attackers = board.getAttackers(to, occ) & board.getOccupancy()[stm];
          
            if (!attackers) break;
            int attacker = Pawn;
          
            int sq = -1;
            const int king = board.getKingSquare(stm);
            const uint64_t targetBit = 1ULL << to;
            for (; attacker <= King && sq < 0; ++attacker) {
                uint64_t candidates = attackers & board.getPieces(attacker, stm);
                while (candidates) {
                    const int candidate = Bitboard::getLsb(candidates);
                    candidates &= candidates - 1;
                    const uint64_t nextOcc = occ & ~(1ULL << candidate);
                    const int kingAfter = attacker == King ? to : king;
                    if (board.getAttackers(kingAfter, nextOcc) & board.getOccupancy()[1 - stm]
                        & ~targetBit) continue;
                    sq = candidate;
                    occ = nextOcc;
                    break;
                }
            }
            if (sq < 0) break;
            --attacker;
            ++depth;
            
            gain[depth] = values[occupant] - gain[depth - 1];
            occupant = attacker;
         
            if (attacker == Pawn && (to / 8 == 0 || to / 8 == 7)) {
                gain[depth] += values[Queen] - values[Pawn];
                occupant = Queen;
            }
            stm = 1 - stm;
        }

        while (depth > 0) {
            gain[depth - 1] = -std::max(-gain[depth - 1], gain[depth]);
            --depth;
        }
        return gain[0];
    }
}
