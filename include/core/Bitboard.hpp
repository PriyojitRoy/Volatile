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

#ifndef VENGINE_BITBOARD_H
#define VENGINE_BITBOARD_H

#include "common.h"
#include "core/Constants.hpp"
#include "core/ConstantArrays.hpp"

#ifdef __BMI2__
#include <immintrin.h>
#endif

namespace VEngine {

    class Bitboard {
    public:
        static uint64_t rookTable[64][4096];
        static uint64_t bishopTable[64][512];
        static uint64_t knightTable[64];
        static uint64_t kingTable[64];
        static uint64_t lineBB[64][64];
        static uint64_t betweenBB[64][64];

        static void init();

    private:
        static void initLineAndBetweenBB();
        static void initLeaperAttacks();
        static void initRookAttacks();
        static void initBishopAttacks();

    public:
        static inline uint64_t getRookAttacks(int sq, uint64_t occupancy) {
#ifdef __BMI2__
            return rookTable[sq][_pext_u64(occupancy, ConstantArrays::BitboardData::rookMasks[sq])];
#else
            occupancy &= ConstantArrays::BitboardData::rookMasks[sq];
            unsigned idx = (occupancy * ConstantArrays::BitboardData::rookMagics[sq]) >> ConstantArrays::BitboardData::rookShifts[sq];
            return rookTable[sq][idx];
#endif
        }

        static inline uint64_t getBishopAttacks(int sq, uint64_t occupancy) {
#ifdef __BMI2__
            return bishopTable[sq][_pext_u64(occupancy, ConstantArrays::BitboardData::bishopMasks[sq])];
#else
            occupancy &= ConstantArrays::BitboardData::bishopMasks[sq];
            unsigned idx = (occupancy * ConstantArrays::BitboardData::bishopMagics[sq]) >> ConstantArrays::BitboardData::bishopShifts[sq];
            return bishopTable[sq][idx];
#endif
        }

        static inline uint64_t getQueenAttacks(int sq, uint64_t occupancy) {
            return getRookAttacks(sq, occupancy) | getBishopAttacks(sq, occupancy);
        }

        static inline uint64_t getKnightAttacks(int sq) { return knightTable[sq]; }
        static inline uint64_t getKingAttacks(int sq) { return kingTable[sq]; }
        static inline uint64_t getPawnAttacksBB(uint64_t bb, int color){
            if (color == White) {
                return (((bb << 7) & notHFile) | ((bb << 9) & notAFile));
            } else {
                return (((bb >> 7) & notAFile) | ((bb >> 9) & notHFile));
            }
        };

        static inline uint64_t getPawnAttacks(int sq, int color) {
            return getPawnAttacksBB(1ULL << sq, color);
        }

        static inline void setBit(uint64_t& bb, int sq) { bb |= (1ULL << sq); }
        static inline void popBit(uint64_t& bb, int sq) { bb &= ~(1ULL << sq); }
        static inline bool getBit(uint64_t bb, int sq) { return bb & (1ULL << sq); }
        static inline int countBits(uint64_t bb) { return __builtin_popcountll(bb); }
        static inline int getLsb(uint64_t bb) { return __builtin_ctzll(bb); }
        static inline void popLsb(uint64_t& bb) { bb &= (bb - 1); }

        static void print(uint64_t bb);
    };
}

#endif // VENGINE_BITBOARD_H