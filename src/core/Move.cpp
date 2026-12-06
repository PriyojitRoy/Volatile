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

#include "core/Move.hpp"
#include "core/Constants.hpp"

namespace VEngine {

    std::string squareToString(int sq) {
        if (sq < 0 || sq > 63) return "-";
        int rank = sq / 8;
        int file = sq % 8;
        
        std::string s = "";
        s += ('a' + file);
        s += ('1' + rank);
        return s;
    }

   std::string Move::toString() const {
        if (data == 0) return "0000"; // Null move/None

        int from = getFrom();
        int to = getTo();
        int flags = getFlags();

        // Convert square index to coordinate 
        auto toCoord = [](int sq) -> std::string {
            char file = 'a' + (sq % 8);
            char rank = '1' + (sq / 8);
            return {file, rank};
        };

        std::string moveStr = toCoord(from) + toCoord(to);

        // Handle Promotions: UCI requires a trailing character (q, r, b, n)
        if (isPromotion()) {
            if (flags == PromotionQueen || flags == PromotionQueenCapture) moveStr += 'q';
            else if (flags == PromotionRook || flags == PromotionRookCapture) moveStr += 'r';
            else if (flags == PromotionBishop || flags == PromotionBishopCapture) moveStr += 'b';
            else if (flags == PromotionKnight || flags == PromotionKnightCapture) moveStr += 'n';
        }

        return moveStr;
    }
}