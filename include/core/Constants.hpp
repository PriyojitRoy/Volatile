#ifndef VENGINE_CONSTANTS_H
#define VENGINE_CONSTANTS_H

#include "common.h"
#include "eval/nnue/Accumulator.hpp"

namespace VEngine {
    
    enum Color {
        White, Black,  Both
    };
    enum PieceType { Pawn, Knight, Bishop, Rook, Queen, King, None };

    enum Square : int {
        SqA1, SqB1, SqC1, SqD1, SqE1, SqF1, SqG1, SqH1,
        SqA2, SqB2, SqC2, SqD2, SqE2, SqF2, SqG2, SqH2,
        SqA3, SqB3, SqC3, SqD3, SqE3, SqF3, SqG3, SqH3,
        SqA4, SqB4, SqC4, SqD4, SqE4, SqF4, SqG4, SqH4,
        SqA5, SqB5, SqC5, SqD5, SqE5, SqF5, SqG5, SqH5,
        SqA6, SqB6, SqC6, SqD6, SqE6, SqF6, SqG6, SqH6,
        SqA7, SqB7, SqC7, SqD7, SqE7, SqF7, SqG7, SqH7,
        SqA8, SqB8, SqC8, SqD8, SqE8, SqF8, SqG8, SqH8,
        SqNone
    };

    enum Direction {
        North = 8, South = -8, East = 1, West = -1,
        NorthEast = 9, NorthWest = 7, SouthEast = -7, SouthWest = -9
    };


    struct EvalState {
        int32_t mg[2];
        int32_t eg[2];
        int32_t phase;
    };

    struct GameState {
        GameState* previous;
        
        uint64_t zorbitKey;
        uint64_t pawnKey; 
        uint64_t minorKey;
        uint64_t majorKey;

        uint64_t checkersBB;
        uint64_t blockers[2];

        EvalState evalState;

        uint32_t castlingRights : 4;
        uint32_t enPassantSq    : 7;
        uint32_t halfMoveClock  : 8;
        uint32_t capturedPiece  : 4; 
        uint32_t movedPiece     : 4; 

#ifdef USE_NNUE
        // Instantly restores NNUE state when unmaking moves
        Accumulator accumulator;
#endif
    };

    constexpr int RookSlots = 4096;
    constexpr int BishopSlots = 512;
    constexpr int MaxPly = 64;
    constexpr int MaxGameMoves = 2048;

    constexpr int Infinity = 50000;
    constexpr int MateValue = 49000;
    constexpr int MateScore = 48000;

    const std::string StartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

    constexpr int CastlingWhiteKingSide = 1;
    constexpr int CastlingWhiteQueenSide = 2;
    constexpr int CastlingBlackKingSide = 4;
    constexpr int CastlingBlackQueenSide = 8;

    constexpr uint64_t notHFile = 0x7F7F7F7F7F7F7F7FULL;
    constexpr uint64_t notAFile = 0xFEFEFEFEFEFEFEFEULL;
    constexpr uint64_t notGHFile = 0x3F3F3F3F3F3F3F3FULL;
    constexpr uint64_t notABFile = 0xFCFCFCFCFCFCFCFCULL;


}

#endif // VENGINE_CONSTANTS_H