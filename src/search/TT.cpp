#include "search/TT.hpp"
#include <algorithm>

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
        ++generation;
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

    void TranspositionTable::store(uint64_t key, Move move, int value, int depth, TTNodeFlag flag) {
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
                const int ageDiff = uint8_t(generation - candidate.age);
                const int worth = candidate.depth - 8 * ageDiff;
                if (worth < worst) { worst = worth; slot = &candidate; }
            }
        } else if (depth < slot->depth - 2 && flag != TT_EXACT && slot->age == generation) {
            return;  // keep a much deeper result for the same position
        }

        if (slot->key != key || move.getData() != 0) slot->move = move;
        slot->key = key;
        slot->value = int16_t(value);
        slot->depth = int16_t(depth);
        slot->flag = uint8_t(flag);
        slot->age = generation;
    }
}
