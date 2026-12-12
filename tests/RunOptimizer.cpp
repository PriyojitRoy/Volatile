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

//NOTE: This is just a test file I used to see the efficieny of the movegen, I build.
//This doesn't need separate testing only if something goes wrong we can see it here.
#include <iostream>
#include <string>
#include <memory>
#include <stdexcept>
#include <array>
#include <regex>
#include <iomanip>
#include <cmath>
#include <thread>
#include <chrono>

// Configuration Variables
const std::string STOCKFISH_PATH = "stockfish";
const std::string VOLATILE_PATH  = "../build/Volatile";
const int PERFT_DEPTH            = 6;

// Regression Tracking Variables (Update these when making optimizations!)
// const uint64_t VOLATILE_BASELINE = 2711097150ULL;
// const uint64_t TOLERANCE = 1500000ULL;

std::string exec(const char* cmd) {
    std::array<char, 128> buffer;
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd, "r"), pclose);
    if (!pipe) {
        throw std::runtime_error("popen() failed!");
    }
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}

uint64_t getInstructions(const std::string& cmd, const std::string& engineInput) {
    std::string fullCmd = "perf stat -e instructions:u " + cmd + " 2>&1 << 'INNER_EOF'\n" + engineInput + "\nINNER_EOF";
    std::string output  = exec(fullCmd.c_str());

    std::regex re("([0-9,]+)\\s+instructions:u");
    std::smatch match;
    if (std::regex_search(output, match, re)) {
        std::string numStr = match[1].str();
        numStr.erase(std::remove(numStr.begin(), numStr.end(), ','), numStr.end());
        return std::stoull(numStr);
    }
    std::cerr << "Failed to parse perf output for command: " << cmd << "\n";
    std::cerr << output << "\n";
    return 0;
}

void printBar(int percentage, const std::string& color) {
    int barWidth = 40;
    int filled   = (percentage * barWidth) / 100;
    std::cout << color << "[";
    for (int i = 0; i < barWidth; ++i) {
        if (i < filled)
            std::cout << "█";
        else
            std::cout << " ";
    }
    std::cout << "]\033[0m ";
}

int main(int argc, char* argv[]) {
    std::cout << "\n======================================================\n";
    std::cout << "   VOLATILE ZERO-COST OPTIMIZER vs STOCKFISH \n";
    std::cout << "======================================================\n\n";

    std::cout << "Running deterministic benchmark (perft " << PERFT_DEPTH << ")...\n\n";

    std::cout << "Measuring Stockfish... " << std::flush;
    uint64_t sfInstr =
        getInstructions(STOCKFISH_PATH, "position startpos\ngo perft " + std::to_string(PERFT_DEPTH) + "\nquit");
    std::cout << sfInstr << " instructions\n";

    // Sleep to let CPU cool down slightly and flush OS buffers
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    std::cout << "Measuring Volatile...  " << std::flush;
    uint64_t volInstr =
        getInstructions(VOLATILE_PATH, "position startpos\nperft " + std::to_string(PERFT_DEPTH) + "\nquit");
    std::cout << volInstr << " instructions\n\n";

    if (sfInstr == 0 || volInstr == 0) {
        std::cerr << "Error running perf. Make sure you are on Linux and have perf installed.\n";
        return 1;
    }

    double ratio = (double)volInstr / (double)sfInstr;

    std::cout << "------------------------------------------------------\n";
    std::cout << "                   PERFORMANCE REPORT                 \n";
    std::cout << "------------------------------------------------------\n";

    std::cout << std::left << std::setw(15) << "Stockfish" << ": ";
    printBar(25, "\033[1;32m"); // Green for SF (base unit)
    std::cout << sfInstr << " instr\n";

    std::cout << std::left << std::setw(15) << "Volatile" << ": ";
    int volFill = std::min(100, (int)(25 * ratio));
    printBar(volFill, "\033[1;31m"); // Red for Volatile
    std::cout << volInstr << " instr\n\n";

    std::cout << "Volatile executes \033[1;31m" << std::fixed << std::setprecision(2) << ratio
              << "x\033[0m CPU instructions per node compared to stockfish.\n";
    std::cout << "======================================================\n";

    return 0;
}
