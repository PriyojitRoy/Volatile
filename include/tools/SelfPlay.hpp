/*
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

#ifndef VENGINE_TOOLS_SELFPLAY_H
#define VENGINE_TOOLS_SELFPLAY_H

#include "common.h"

namespace VEngine::SelfPlay {

    // Self-play games for Texel tuning. Volatile plays itself at a fixed node budget per
    // move and writes quiet positions from each game as "<fen> [<result>]" lines, with the
    // result from White's view (1.0, 0.5, 0.0), the format the Texel tuner reads.
    struct Options {
        std::string output;          // EPD file the positions are appended to
        std::string book;            // optional EPD/FEN book; empty = the start position
        int games = 1000;
        int threads = 1;
        int nodes = 5000;            // per move, jittered by +-10% so games do not repeat
        int randomPlies = 8;         // random moves played after the book line
        int maxOpeningScore = 400;   // discard openings the first search scores beyond this
        int samplesPerGame = 10;     // quiet positions kept per game (picked at random)
        uint64_t seed = 0;           // 0 = random
    };

    // Plays the games and returns the number of positions written.
    uint64_t run(const Options& options, std::ostream& log);

    // Parses "key=value" arguments (output=, book=, games=, threads=, nodes=, random=,
    // maxopening=, samples=, seed=). Returns false and explains why on a bad argument.
    bool parse(int argc, char* argv[], Options& options, std::ostream& err);
}

#endif // VENGINE_TOOLS_SELFPLAY_H
