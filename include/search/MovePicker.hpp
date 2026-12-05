#ifndef VENGINE_SEARCH_MOVEPICKER_H
#define VENGINE_SEARCH_MOVEPICKER_H

#include "core/Board.hpp"
#include "core/Move.hpp"
#include "core/MoveGen.hpp"
#include "search/SearchConstants.hpp"

namespace VEngine {
    struct Stack;
    struct HistoryTables;
    
    enum class MovePickerStage {
        TT_MOVE,
        GEN_CAPTURES,
        GOOD_CAPTURES,
        KILLER_1,
        KILLER_2,
        GEN_QUIETS,
        QUIETS,
        BAD_CAPTURES,
        DONE
    };

    class MovePicker {
    public:
        MovePicker(HistoryTables& tables, Board& board, Move ttMove, int ply, Stack* ss, bool qSearch, bool inCheck);
        Move nextMove();
        int seeScore();
        bool seeAtLeast(int threshold);

    private:
        HistoryTables& tables;
        Board& board;
        Move ttMove;
        int ply;
        Move killers[2];
        
        Stack* ss;
        bool qSearch;
        bool inCheck;

        MoveList moves;
        int scores[256];
        int seeScores[256];
        Move lastMove;
        int lastSee = INF;
        bool nonnegative = false;
        int currentIndex;
        Move badCaptures[256];
        int badSeeScores[256];
        int numBadCaptures;
        int badCaptureIndex;

        MovePickerStage stage;

        void scoreCaptures();
        void scoreQuiets();
        Move selectBest(int startIdx);
        bool isPseudoLegal(Move m);
    };
}

#endif // VENGINE_SEARCH_MOVEPICKER_H
