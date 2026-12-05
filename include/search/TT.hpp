#ifndef VENGINE_SEARCH_TT_H
#define VENGINE_SEARCH_TT_H
#include <cstdint>
#include "core/Move.hpp"
#include "search/SearchConstants.hpp"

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
        void store(uint64_t key, Move move, int value, int depth, TTNodeFlag flag);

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
