#ifndef VENGINE_EVAL_HCE_PAWNFEATURES_H
#define VENGINE_EVAL_HCE_PAWNFEATURES_H

#include "core/Bitboard.hpp"
#include "eval/hce/EvaluateConstants.hpp"

namespace VEngine {

enum class PawnFeature { Doubled, Passed, Isolated, Phalanx };

template<class Sink>
inline void visitPawnFeatures(const uint64_t (&pawns)[2], Sink&& sink) {
    for (int color = White; color <= Black; ++color) {
        uint64_t remaining = pawns[color];

        while (remaining) {
            const int square = Bitboard::getLsb(remaining);
            Bitboard::popLsb(remaining);

            const int rank = square / 8;
            const int file = square % 8;
            const int tableSquare = color == White ? square ^ 56 : square;
            const uint64_t fileMask = 0x0101010101010101ULL << file;
            const uint64_t adjacent = ((fileMask << 1) & ~0x0101010101010101ULL)
                                    | ((fileMask >> 1) & ~0x8080808080808080ULL);
            const uint64_t forward = color == White
                ? (rank == 7 ? 0ULL : ~((1ULL << (8 * (rank + 1))) - 1))
                : (1ULL << (8 * rank)) - 1;

            if (pawns[color] & fileMask & forward)
                sink(PawnFeature::Doubled, color == White ? 7 - file : file, color);

            if (!(pawns[1 - color] & (fileMask | adjacent) & forward))
                sink(PawnFeature::Passed, tableSquare, color);

            if (!(pawns[color] & adjacent))
                sink(PawnFeature::Isolated, tableSquare, color);

            if (file != 0 && (pawns[color] & (1ULL << (square - 1))))
                sink(PawnFeature::Phalanx, color == White ? rank : 7 - rank, color);
        }
    }
}

template<class Sink>
inline void visitPawnScores(const uint64_t (&pawns)[2], Sink& sink) {
    visitPawnFeatures(pawns, [&](PawnFeature feature, int index, int color) {
        switch (feature) {
            case PawnFeature::Doubled: sink(doubled_pawn_penalty[index], color, 1); break;
            case PawnFeature::Passed: sink(passed_pawns[index], color, 1); break;
            case PawnFeature::Isolated: sink(isolated_pawns[index], color, 1); break;
            case PawnFeature::Phalanx: sink(phalanx_pawns[index], color, 1); break;
        }
    });
}

}

#endif // VENGINE_EVAL_HCE_PAWNFEATURES_H
