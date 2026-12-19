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

#ifndef VENGINE_SEARCH_TT_H
#define VENGINE_SEARCH_TT_H
#include "common.h"
#include "core/Move.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

    enum TTNodeFlag { TT_EXACT, TT_LOWERBOUND, TT_UPPERBOUND };

    // The raw static eval of a position, before fifty-move damping and correction, is kept so
    // that a later visit does not evaluate again; TT_NO_EVAL marks entries without one.
    constexpr int TT_NO_EVAL = -32768;

    struct alignas(16) TTEntry {
        uint64_t key;
        Move move;
        int16_t value;
        int16_t eval;
        uint8_t depth;
        uint8_t flag : 2;
        uint8_t pv : 1;      // the position was on a principal variation when stored
        uint8_t age : 5;     // TranspositionTable::generation, which counts searches modulo 32
    };
    static_assert(sizeof(TTEntry) == 16, "four TT entries must fill one cache line");

    // Scores at or beyond this bound are distance-dependent (mate and tablebase results)
    // and are stored relative to the node rather than the root.
    constexpr int SCORE_DECISIVE = TB_WIN_SCORE - MAX_PLY;

    inline int scoreToTT(int value, int ply) {
        if (value >= SCORE_DECISIVE) return value + ply;
        if (value <= -SCORE_DECISIVE) return value - ply;
        return value;
    }

    inline int scoreFromTT(int value, int ply) {
        if (value >= SCORE_DECISIVE) return value - ply;
        if (value <= -SCORE_DECISIVE) return value + ply;
        return value;
    }

    class TranspositionTable {
    public:
        static constexpr int ClusterSize = 4;

        TranspositionTable(unsigned long mb);
        TranspositionTable(const TranspositionTable&) = delete;
        TranspositionTable& operator=(const TranspositionTable&) = delete;
        ~TranspositionTable();

        inline void prefetch(uint64_t key) const {
            __builtin_prefetch(&table[bucketIndex(key)]);
        }
        // Multiply-high maps the key uniformly onto [0, numClusters) without a division.
        inline uint64_t bucketIndex(uint64_t key) const {
            return uint64_t((unsigned __int128)key * numClusters >> 64);
        }
        void clear();
        void newSearch();
        void resize(unsigned long mb);
        bool probe(uint64_t key, TTEntry& entry);
        void store(uint64_t key, Move move, int value, int depth, TTNodeFlag flag, int eval = TT_NO_EVAL,
                   bool pv = false);

    private:
        struct alignas(64) Cluster {
            TTEntry entries[ClusterSize];
        };
        static_assert(sizeof(Cluster) == 64, "a TT cluster must fill one cache line");

        uint8_t generation = 0;
        Cluster* table = nullptr;
        uint64_t numClusters = 0;

        void allocate(unsigned long mb);
    };


}

#endif // VENGINE_SEARCH_TT_H
