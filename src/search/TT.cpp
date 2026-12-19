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

#include "search/TT.hpp"

#include <algorithm>

#include "common.h"
#include "core/Move.hpp"

namespace VEngine {

    TranspositionTable::TranspositionTable(unsigned long mb) {
        allocate(mb);
    }

    TranspositionTable::~TranspositionTable() {
        delete[] table;
    }

    void TranspositionTable::allocate(unsigned long mb) {
        delete[] table;
        numClusters = std::max<uint64_t>(1, (mb * 1024ULL * 1024ULL) / sizeof(Cluster));
        table = new Cluster[numClusters];
        clear();
    }

    void TranspositionTable::newSearch() {
        generation = (generation + 1) & 31;
    }

    void TranspositionTable::clear() {
        generation = 0;
        std::fill(table, table + numClusters, Cluster{});
    }

    void TranspositionTable::resize(unsigned long mb) {
        allocate(mb);
    }

    bool TranspositionTable::probe(uint64_t key, TTEntry& entry) {
        Cluster& cluster = table[bucketIndex(key)];
        for (TTEntry& slot : cluster.entries) {
            if (slot.key == key) {
                slot.age = generation;
                entry = slot;
                return true;
            }
        }
        return false;
    }

    void TranspositionTable::store(uint64_t key, Move move, int value, int depth, TTNodeFlag flag, int eval, bool pv) {
        Cluster& cluster = table[bucketIndex(key)];

        // Prefer the entry for this key, then an empty slot, then the least valuable entry:
        // shallow and from older searches first.
        TTEntry* slot = nullptr;
        for (TTEntry& candidate : cluster.entries) {
            if (candidate.key == key) { slot = &candidate; break; }
        }
        if (!slot) {
            int worst = 1 << 30;
            for (TTEntry& candidate : cluster.entries) {
                if (candidate.key == 0 && candidate.depth == 0 && candidate.move.getData() == 0) {
                    slot = &candidate;
                    break;
                }
                const int ageDiff = (generation - candidate.age) & 31;
                const int worth = candidate.depth - 8 * ageDiff;
                if (worth < worst) { worst = worth; slot = &candidate; }
            }
        } else if (depth < slot->depth - 2 && flag != TT_EXACT && slot->age == generation) {
            return;  // keep a much deeper result for the same position
        }

        if (slot->key != key || move.getData() != 0) slot->move = move;
        if (slot->key != key || eval != TT_NO_EVAL) slot->eval = int16_t(std::abs(eval) < 32000 ? eval : TT_NO_EVAL);
        slot->key = key;
        slot->value = int16_t(value);
        slot->depth = uint8_t(std::clamp(depth, 0, 255));
        slot->flag = uint8_t(flag);
        slot->pv = pv;
        slot->age = generation;
    }
}
