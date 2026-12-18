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
        // Called once late-move pruning starts: the remaining quiet moves would be pruned too,
        // so they are neither generated nor sorted, and the bad captures follow at once.
        void skipQuiets() { skipQuietMoves = true; }

    private:
        HistoryTables& tables;
        Board& board;
        Move ttMove;
        int ply;
        Move killers[2];
        
        Stack* ss;
        bool qSearch;
        bool inCheck;
        bool skipQuietMoves = false;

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
