#ifndef VENGINE_MOVEGEN_H
#define VENGINE_MOVEGEN_H

#include "common.h"
#include "core/Board.hpp"
#include "core/Move.hpp"

namespace VEngine {

    struct MoveList {
        Move moves[256];
        int count;

        MoveList() : count(0) {}

        inline void add(const Move& move) {
            moves[count++] = move;
        }

        inline void reset() {
            count = 0;
        }
        
        inline int size() const {
            return count;
        }
        
        inline const Move& operator[](int index) const {
            return moves[index];
        }
    };

    class MoveGen {
    public:
    static void generateAllMoves(const Board& board, MoveList& moveList);
    static void generateCaptures(const Board& board, MoveList& moveList);
    static void generateQuiets(const Board& board, MoveList& moveList);
    static void generateLegalMoves(const Board& board, MoveList& moveList);

    private:
        static void generatePawnMoves(const Board& board, MoveList& moveList, uint64_t pawns, uint64_t targetMask, uint64_t pinned, uint64_t checkers);
        static void addPromotions(int from, int to, MoveList& moves, bool capture);
        static void generateKnightMoves(const Board& board, MoveList& moveList, uint64_t knights, uint64_t targetMask);
        static void generateBishopMoves(const Board& board, MoveList& moveList, uint64_t bishops, uint64_t targetMask);
        static void generateRookMoves(const Board& board, MoveList& moveList, uint64_t rooks, uint64_t targetMask);
        static void generateQueenMoves(const Board& board, MoveList& moveList, uint64_t queens, uint64_t targetMask);
        static void generateKingMoves(const Board& board, MoveList& moveList, uint64_t targetMask, bool strictlyLegal = false);
        static void generateCastlingMoves(const Board& board, MoveList& moveList, bool strictlyLegal = false);
    };
}

#endif // VENGINE_MOVEGEN_H