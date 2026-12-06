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

#ifndef VENGINE_SEARCH_DATAGEN_H
#define VENGINE_SEARCH_DATAGEN_H
#include "core/Board.hpp"
#include <string>
#include <vector>
#include <cstdint>

namespace VEngine {

    #pragma pack(push, 1)
    struct PackedEntry {
        uint8_t squares[32]; 
        int16_t score;       
        int8_t result;       
        uint8_t flags;       
    };
    #pragma pack(pop)

    struct TrainingEntry {
        Board board;
        int score;
        int result;
    };

    class Datagen {
    public:
        struct TunableParams {
            double c1;
            double c2;
        };

        static void generateData(int gamesToPlay, const std::string& epdFile, const std::string& outputFile);
        static void runSPSATuner(const std::string& epdFile);

    private:
        static std::vector<std::string> loadEPD(const std::string& filename);
        static int checkGameOver(Board& board);
        static uint8_t getPieceAtSquare(const Board& board, int sq);
        static PackedEntry compressPosition(const TrainingEntry& entry);
        static void writeToBinaryFile(const std::vector<TrainingEntry>& gamePositions, const std::string& outputFile);

        static void applyParams(const TunableParams& p);
        static double playMatch(const Board& board, const TunableParams& whiteParams, const TunableParams& blackParams);
    };
}

#endif // VENGINE_SEARCH_DATAGEN_H