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

#include "uci/UCIHandler.hpp"
#include "core/Board.hpp"
#include "search/TT.hpp"
#include "search/OpeningBook.hpp"
#include "tools/Bench.hpp"
#include "tools/Datagen.hpp"

int main(int argc, char* argv[]) {
    VEngine::Board board;
    board.initZobrist();

    if (argc > 1) {
        std::string command = argv[1];

        if (command == "bench") {
            const int depth = argc > 2 ? std::stoi(argv[2]) : VEngine::Bench::DEFAULT_DEPTH;
            VEngine::Bench::run(depth, std::cout);
            return 0;
        }
        else if (command == "datagen") {
            if (argc < 5) {
                std::cout << "Error: Missing arguments." << std::endl;
                std::cout << "Usage: ./Volatile datagen <epd_file> <output_file.bin> <num_games>" << std::endl;
                return 1;
            }

            std::string epdFile = argv[2];
            std::string outputFile = argv[3];
            int numGames = std::stoi(argv[4]);
            
            std::cout << "--- Starting Data Generation ---" << std::endl;
            std::cout << "Opening Book : " << epdFile << std::endl;
            std::cout << "Output File  : " << outputFile << std::endl;
            std::cout << "Number of Games : " << numGames << std::endl;

            VEngine::Datagen::generateData(numGames, epdFile, outputFile);
            
            return 0; 
        }
        else if (command == "tune") {
            if (argc < 3) {
                std::cout << "Error: Missing EPD file for tuning." << std::endl;
                std::cout << "Usage: ./Volatile tune <epd_file>" << std::endl;
                return 1;
            }

            std::string epdFile = argv[2];
            
            std::cout << "--- Starting Native SPSA Tuning ---" << std::endl;
            std::cout << "Opening Book : " << epdFile << std::endl;

            VEngine::Datagen::runSPSATuner(epdFile);
            
            return 0; 
        }
    }

    VEngine::UCIHandler handler;

    std::cout << "Type 'help' to see a list of available commands." << std::endl;

    handler.loop();

    return 0;
}