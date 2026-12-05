#ifndef VENGINE_SEARCH_TIMEMANAGER_H
#define VENGINE_SEARCH_TIMEMANAGER_H
#include <cstdint>

namespace VEngine {
    struct TimeLimits {
        bool infinite = false;
        int depth = 0;
        int movetime = 0;
        int wtime = 0;
        int btime = 0;
        int winc = 0;
        int binc = 0;
        int movesToGo = 0;
        int moveOverhead = 50;   // ms
    };

    class TimeManager {
    public:
        int optTime;
        int maxTime;
        int baseOpt;
        double bestMoveChanges = 0;   // decays by half per iteration, +1 on a change
        double scoreAverage = 0;
        bool haveScore = false;

        void init(const TimeLimits& limits, int sideToMove, int ply = 30);
        void update(int currentDepth, uint64_t bestMoveNodes, uint64_t totalNodes, bool bestMoveChanged, int score);
        bool softLimitReached(int elapsedMs) const;
        bool hardLimitReached(int elapsedMs) const;
    };
}
#endif // VENGINE_SEARCH_TIMEMANAGER_H
