#include "search/See.hpp"
#include "core/Board.hpp"
#include "core/Bitboard.hpp"
#include <algorithm>

namespace VEngine {
    int see(const Board& board, Move move) {

        const int values[] = {100, 305, 333, 563, 900, 20000, 0};
       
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
          
            while (!(attackers & board.getPieces(attacker, stm))) ++attacker;
            int sq = Bitboard::getLsb(attackers & board.getPieces(attacker, stm));
            occ &= ~(1ULL << sq);
           
            if (attacker == King && (board.getAttackers(to, occ) & board.getOccupancy()[1 - stm])) break;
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
