#ifndef VENGINE_EVAL_HCE_MOBILITYFEATURES_H
#define VENGINE_EVAL_HCE_MOBILITYFEATURES_H

#include "core/Bitboard.hpp"

namespace VEngine {

inline uint64_t mobilityPawnAttacks(uint64_t pawns, int color) {
    uint64_t attacks = 0;
    while (pawns) {
        const int square = Bitboard::getLsb(pawns);
        Bitboard::popLsb(pawns);
        attacks |= Bitboard::getPawnAttacks(square, color);
    }
    return attacks;
}

inline uint64_t safeMobilityArea(uint64_t pawns, uint64_t enemyPawnAttacks,
                                 uint64_t occupancy, int color) {
    const uint64_t blocked = color == White
        ? ((pawns << 8) & occupancy) >> 8
        : ((pawns >> 8) & occupancy) << 8;

    return ~(pawns | enemyPawnAttacks | blocked);
}

enum class PieceActivity { Mobility, Restricted, InnerKingZone, OuterKingZone };

template<class Sink>
inline void visitPieceActivity(int piece, uint64_t attacks, uint64_t mobilityArea,
                               uint64_t innerRing, uint64_t outerRing, Sink&& sink) {
    const int mobility = Bitboard::countBits(attacks & mobilityArea);
    sink(PieceActivity::Mobility, mobility < 27 ? mobility : 27, 1);

    if (mobility == 0 && (piece == Knight || piece == Bishop))
        sink(PieceActivity::Restricted, 0, -1);

    if (piece != King) {
        if (const uint64_t inner = attacks & innerRing)
            sink(PieceActivity::InnerKingZone, piece - 1, Bitboard::countBits(inner));

        if (const uint64_t outer = attacks & outerRing)
            sink(PieceActivity::OuterKingZone, piece - 1, Bitboard::countBits(outer));
    }
}

}

#endif // VENGINE_EVAL_HCE_MOBILITYFEATURES_H
