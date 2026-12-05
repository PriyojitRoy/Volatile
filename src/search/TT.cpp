#include "search/TT.hpp"

namespace VEngine {

    TranspositionTable::TranspositionTable(unsigned long mb) {
        numEntries = (mb * 1024ULL * 1024ULL) / sizeof(TTEntry);
        table = new TTEntry[numEntries];
        clear();
    }

    TranspositionTable::~TranspositionTable() {
        delete[] table;
    }

    void TranspositionTable::newSearch() {
        ++generation;
    }

    void TranspositionTable::clear() {
        generation = 0;
        if (table != nullptr) {
           for (size_t i = 0; i < numEntries; i++) {
               table[i] = TTEntry();
            }
        }
    }
    void TranspositionTable::resize(unsigned long mb) {
        if (table != nullptr) {
            delete[] table;
        }
        numEntries = (mb * 1024ULL * 1024ULL) / sizeof(TTEntry);
        table = new TTEntry[numEntries];
        clear();
    }

    bool TranspositionTable::probe(uint64_t key, TTEntry& entry) {
        TTEntry* slot = &table[key % numEntries];
        if (slot->key == key) {
            slot->age = generation;
            entry = *slot;
            return true;
        }
        return false;
    }

    void TranspositionTable::store(uint64_t key, Move move, float value, int depth, TTNodeFlag flag) {
        TTEntry* slot = &table[key % numEntries];
        
        if (slot->key != key && slot->age == generation && depth < slot->depth) return; 
        
        
        if (slot->key == key && depth < slot->depth - 2 && flag != TT_EXACT && slot->age == generation) return; 
        

        if (slot->key != key || move.getData() != 0) slot->move = move;
        slot->key = key;
        slot->value = value;
        slot->depth = depth;
        slot->flag = flag;
        slot->age = generation;
    }
}

