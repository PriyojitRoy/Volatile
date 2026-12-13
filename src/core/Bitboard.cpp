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

#include "core/Bitboard.hpp"

#include "common.h"
#include "core/ConstantArrays.hpp"
#include "core/Constants.hpp"

namespace VEngine {

    uint64_t Bitboard::rookTable[64][4096];
    uint64_t Bitboard::bishopTable[64][512];
    uint64_t Bitboard::knightTable[64];
    uint64_t Bitboard::kingTable[64];
    uint64_t Bitboard::lineBB[64][64];
    uint64_t Bitboard::betweenBB[64][64];


    uint64_t generateKnightAttacks(int sq) {
        uint64_t attacks = 0ULL;
        uint64_t bb = (1ULL << sq);
        
        if ((bb << 17) & notAFile) attacks |= (bb << 17);
        if ((bb << 15) & notHFile) attacks |= (bb << 15);
        if ((bb << 10) & notABFile) attacks |= (bb << 10);
        if ((bb << 6)  & notGHFile) attacks |= (bb << 6);
        
        if ((bb >> 17) & notHFile) attacks |= (bb >> 17);
        if ((bb >> 15) & notAFile) attacks |= (bb >> 15);
        if ((bb >> 10) & notGHFile) attacks |= (bb >> 10);
        if ((bb >> 6)  & notABFile) attacks |= (bb >> 6);
        
        return attacks;
    }

    uint64_t generateKingAttacks(int sq) {
        uint64_t attacks = 0ULL;
        uint64_t bb = (1ULL << sq);

        if (bb << 8) attacks |= (bb << 8); // North
        if (bb >> 8) attacks |= (bb >> 8); // South
        if ((bb << 1) & notAFile) attacks |= (bb << 1); // East
        if ((bb >> 1) & notHFile) attacks |= (bb >> 1); // West
        
        if ((bb << 9) & notAFile) attacks |= (bb << 9); // NE
        if ((bb << 7) & notHFile) attacks |= (bb << 7); // NW
        if ((bb >> 7) & notAFile) attacks |= (bb >> 7); // SE
        if ((bb >> 9) & notHFile) attacks |= (bb >> 9); // SW
        
        return attacks;
    }

    uint64_t generateRookAttacksSlow(int sq, uint64_t occ) {
        uint64_t attacks = 0ULL;
        int r = sq / 8;
        int f = sq % 8;

        for (int i = r + 1; i < 8; i++) {
            attacks |= (1ULL << (i * 8 + f));
            if (occ & (1ULL << (i * 8 + f))) break;
        }
        for (int i = r - 1; i >= 0; i--) {
            attacks |= (1ULL << (i * 8 + f));
            if (occ & (1ULL << (i * 8 + f))) break;
        }
        for (int i = f + 1; i < 8; i++) {
            attacks |= (1ULL << (r * 8 + i));
            if (occ & (1ULL << (r * 8 + i))) break;
        }
        for (int i = f - 1; i >= 0; i--) {
            attacks |= (1ULL << (r * 8 + i));
            if (occ & (1ULL << (r * 8 + i))) break;
        }
        return attacks;
    }

    uint64_t generateBishopAttacksSlow(int sq, uint64_t occ) {
        uint64_t attacks = 0ULL;
        int r = sq / 8;
        int f = sq % 8;

        for (int i = r + 1, j = f + 1; i < 8 && j < 8; i++, j++) {
            attacks |= (1ULL << (i * 8 + j));
            if (occ & (1ULL << (i * 8 + j))) break;
        }
        for (int i = r - 1, j = f + 1; i >= 0 && j < 8; i--, j++) {
            attacks |= (1ULL << (i * 8 + j));
            if (occ & (1ULL << (i * 8 + j))) break;
        }
        for (int i = r + 1, j = f - 1; i < 8 && j >= 0; i++, j--) {
            attacks |= (1ULL << (i * 8 + j));
            if (occ & (1ULL << (i * 8 + j))) break;
        }
        for (int i = r - 1, j = f - 1; i >= 0 && j >= 0; i--, j--) {
            attacks |= (1ULL << (i * 8 + j));
            if (occ & (1ULL << (i * 8 + j))) break;
        }
        return attacks;
    }

  
    void Bitboard::initLineAndBetweenBB() {
        for (int sq1 = 0; sq1 < 64; sq1++) {
            for (int sq2 = 0; sq2 < 64; sq2++) {
                Bitboard::lineBB[sq1][sq2] = 0ULL;
                Bitboard::betweenBB[sq1][sq2] = 0ULL;
                if (sq1 == sq2) continue;

                int r1 = sq1 / 8, f1 = sq1 % 8;
                int r2 = sq2 / 8, f2 = sq2 % 8;

                if (r1 == r2 || f1 == f2 || abs(r1 - r2) == abs(f1 - f2)) {
                    int dr = (r2 - r1 > 0) ? 1 : ((r2 - r1 < 0) ? -1 : 0);
                    int df = (f2 - f1 > 0) ? 1 : ((f2 - f1 < 0) ? -1 : 0);
                    
                    int r = r1, f = f1;
                    while (r >= 0 && r < 8 && f >= 0 && f < 8) {
                        Bitboard::lineBB[sq1][sq2] |= (1ULL << (r * 8 + f));
                        r += dr; f += df;
                    }
                    r = r1 - dr; f = f1 - df;
                    while (r >= 0 && r < 8 && f >= 0 && f < 8) {
                        Bitboard::lineBB[sq1][sq2] |= (1ULL << (r * 8 + f));
                        r -= dr; f -= df;
                    }
                    
                    r = r1 + dr; f = f1 + df;
                    while ((r != r2 || f != f2) && (r >= 0 && r < 8 && f >= 0 && f < 8)) {
                        Bitboard::betweenBB[sq1][sq2] |= (1ULL << (r * 8 + f));
                        r += dr; f += df;
                    }
                }
            }
        }
    }

    void Bitboard::initLeaperAttacks() {
        for (int sq = 0; sq < 64; sq++) {
            Bitboard::knightTable[sq] = generateKnightAttacks(sq);
            Bitboard::kingTable[sq] = generateKingAttacks(sq);
        }
    }

    void Bitboard::initRookAttacks() {
        for (int sq = 0; sq < 64; sq++) {
            uint64_t mask = ConstantArrays::BitboardData::rookMasks[sq];
            int bits = Bitboard::countBits(mask); 
            int variations = 1 << bits;
            
            for (int i = 0; i < variations; i++) {
                uint64_t occ = 0ULL;
                int b = 0;
                for(int bitIdx = 0; bitIdx < 64; bitIdx++) {
                    if(mask & (1ULL << bitIdx)) {
                        if(i & (1 << b)) occ |= (1ULL << bitIdx);
                        b++;
                    }
                }
#ifdef __BMI2__
                int idx = _pext_u64(occ, mask);
#else
                int idx = (int)((occ * ConstantArrays::BitboardData::rookMagics[sq]) >> ConstantArrays::BitboardData::rookShifts[sq]);
#endif
                Bitboard::rookTable[sq][idx] = generateRookAttacksSlow(sq, occ);
            }
        }
    }

    void Bitboard::initBishopAttacks() {
        for (int sq = 0; sq < 64; sq++) {
            uint64_t mask = ConstantArrays::BitboardData::bishopMasks[sq];
            int bits = Bitboard::countBits(mask);
            int variations = 1 << bits;
            
            for (int i = 0; i < variations; i++) {
                uint64_t occ = 0ULL;
                int b = 0;
                for(int bitIdx = 0; bitIdx < 64; bitIdx++) {
                    if(mask & (1ULL << bitIdx)) {
                        if(i & (1 << b)) occ |= (1ULL << bitIdx);
                        b++;
                    }
                }
#ifdef __BMI2__
                int idx = _pext_u64(occ, mask);
#else
                int idx = (int)((occ * ConstantArrays::BitboardData::bishopMagics[sq]) >> ConstantArrays::BitboardData::bishopShifts[sq]);
#endif
                Bitboard::bishopTable[sq][idx] = generateBishopAttacksSlow(sq, occ);
            }
        }
    }

    void Bitboard::init() {
        std::cout << "Initializing Bitboards..." << std::endl;
        initLineAndBetweenBB();
        initLeaperAttacks();
        initRookAttacks();
        initBishopAttacks();
        std::cout << "Bitboards Initialized!" << std::endl;
    }

    void Bitboard::print(uint64_t bb) {
        for (int r = 7; r >= 0; r--) {
            std::cout << r + 1 << " ";
            for (int f = 0; f < 8; f++) {
                int sq = r * 8 + f;
                std::cout << (getBit(bb, sq) ? "1 " : ". ");
            }
            std::cout << std::endl;
        }
        std::cout << "  a b c d e f g h" << std::endl << std::endl;
    }
}