#pragma once

#include "core/Move.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {

struct HistoryTables {
    Move killers[MAX_PLY][2];
    int history[2][64][64];
    int captureHistory[6][6][64];
    Move counterMoves[12][64];
    Move plyMoves[MAX_PLY];
    int contHistory[6][64][6][64];
    int failHighCount[MAX_PLY+10];
    int pawnCorrHist[2][16384];
    int nonPawnCorrHist[2][16384];
    int minorCorrHist[2][16384];
    int majorCorrHist[2][16384];

};

}
