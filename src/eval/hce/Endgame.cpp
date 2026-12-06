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

#include "eval/hce/Evaluate.hpp"
#include "core/Bitboard.hpp"
#include "eval/hce/Endgame.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include <algorithm>

namespace VEngine {
    
    int Endgame::scaleFactor(const Board& board, int phase) {
        
        if (board.isInsufficientMaterial()) return 0;
        if (phase >= 12) return 128;
        if (!(board.getPieces(Pawn, Both) | board.getPieces(Rook, Both) | board.getPieces(Queen, Both))) {
            int whiteKnights = Bitboard::countBits(board.getPieces(Knight, White));
            int blackKnights = Bitboard::countBits(board.getPieces(Knight, Black));
            int whiteMinors = Bitboard::countBits(board.getPieces(Knight, White) | board.getPieces(Bishop, White));
            int blackMinors = Bitboard::countBits(board.getPieces(Knight, Black) | board.getPieces(Bishop, Black));
            if ((whiteKnights == 2 && whiteMinors == 2 && blackMinors == 0) ||
                (blackKnights == 2 && blackMinors == 2 && whiteMinors == 0)) return 16;
            if (whiteMinors == 1 && blackMinors == 1) return 32;
        }
        if (!(board.getPieces(Knight, Both) | board.getPieces(Rook, Both) | board.getPieces(Queen, Both)) &&
            Bitboard::countBits(board.getPieces(Bishop, White)) == 1 &&
            Bitboard::countBits(board.getPieces(Bishop, Black)) == 1) {
            int white = Bitboard::getLsb(board.getPieces(Bishop, White));
            int black = Bitboard::getLsb(board.getPieces(Bishop, Black));
            if (((white / 8 + white % 8) & 1) != ((black / 8 + black % 8) & 1)) return 40;
        }

        // Stronger side by material (not by eval), so the scale stays independent of the eval terms.
        auto count = [&](int piece, int color) { return Bitboard::countBits(board.getPieces(piece, color)); };
        auto nonPawn = [&](int c) {
            return 3 * (count(Knight, c) + count(Bishop, c)) + 5 * count(Rook, c) + 9 * count(Queen, c);
        };
        const int material[2] = {nonPawn(White) + count(Pawn, White), nonPawn(Black) + count(Pawn, Black)};
        int scale = 128;

        // Opposite-coloured bishops with other pieces still drawish, less so than pure OCB.
        if (count(Bishop, White) == 1 && count(Bishop, Black) == 1 && nonPawn(White) == nonPawn(Black)) {
            const int white = Bitboard::getLsb(board.getPieces(Bishop, White));
            const int black = Bitboard::getLsb(board.getPieces(Bishop, Black));
            if (((white / 8 + white % 8) & 1) != ((black / 8 + black % 8) & 1))
                scale = board.getPieces(Queen, Both) ? 104 : 80;
        }
        if (material[White] == material[Black]) return scale;

        const int strong = material[White] > material[Black] ? White : Black;
        const int weak = 1 - strong;
        const int strongPawns = count(Pawn, strong), weakPawns = count(Pawn, weak);

        // Without pawns, an edge of at most a minor piece rarely wins.
        if (strongPawns == 0 && nonPawn(strong) - nonPawn(weak) <= 3)
            scale = std::min(scale, weakPawns ? 8 : 16);

        // Rook endgame, one extra pawn, all pawns on one flank.
        constexpr uint64_t QUEENSIDE = 0x0F0F0F0F0F0F0F0FULL;
        const uint64_t pawns = board.getPieces(Pawn, Both);
        if (count(Rook, White) == 1 && count(Rook, Black) == 1
            && nonPawn(White) == 5 && nonPawn(Black) == 5
            && strongPawns - weakPawns == 1
            && (!(pawns & QUEENSIDE) || !(pawns & ~QUEENSIDE)))
            scale = std::min(scale, 64);

        // Fewer pawns for the stronger side means fewer ways to convert.
        if (strongPawns <= 3) scale = std::min(scale, 72 + 14 * strongPawns);
        return scale;
    }

}
