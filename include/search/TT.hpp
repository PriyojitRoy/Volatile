#ifndef VENGINE_SEARCH_TT_H
#define VENGINE_SEARCH_TT_H
#include <cstdint>
#include "core/Move.hpp"

namespace VEngine {

    enum TTNodeFlag { TT_EXACT, TT_LOWERBOUND, TT_UPPERBOUND };

    struct alignas(16) TTEntry {
        uint64_t key;
        Move move;
        int16_t value;
        int16_t depth;
        uint8_t flag;
        uint8_t age;
    };

    class TranspositionTable {
    public:
        
        TranspositionTable(unsigned long mb);
        TranspositionTable(const TranspositionTable&) = delete;
        TranspositionTable& operator=(const TranspositionTable&) = delete;
        ~TranspositionTable();
        inline void prefetch(uint64_t key) const {
            __builtin_prefetch(&table[key % numEntries]);
        }
        void clear();
        void newSearch();
        void resize(unsigned long mb);
        bool probe(uint64_t key, TTEntry& entry);
        void store(uint64_t key, Move move, float value, int depth, TTNodeFlag flag);

    private:
        uint8_t generation = 0;
        TTEntry* table;
        uint64_t numEntries;
    };


}

#endif // VENGINE_SEARCH_TT_H