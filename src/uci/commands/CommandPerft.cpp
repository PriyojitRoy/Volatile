/*
 * SPDX-License-Identifier: MIT
 *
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

#include "common.h"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/MoveGen.hpp"
#include "search/MovePicker.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/TT.hpp"
#include "uci/UCIHandler.hpp"
#include "uci/commands/Commands.hpp"

namespace VEngine {



    namespace Commands {

        static uint64_t runPerftHelper(Board& b, int depth) {
            if (depth == 0) return 1ULL;

            MoveList moves;
            MoveGen::generateLegalMoves(b, moves);
            
            uint64_t nodes = 0;
            
            if (depth == 1) {
                return moves.size();
            }

            for (int i = 0; i < moves.size(); i++) {
                GameState st;
                b.makeMove(moves[i], st);
                nodes += runPerftHelper(b, depth - 1);
                b.unmakeMove(moves[i]);
            }
            return nodes;
        }

        static uint64_t runMPerftHelper(Search& searcher, Board& board, int depth, int ply) {
            if (depth == 0) return 1;
            
            Stack stack[MAX_PLY + 10] = {};
            Stack* ss = stack + 2;

            TTEntry ttEntry;
            Move ttMove;
            if (searcher.tt.probe(board.getZorbitKey(), ttEntry)) ttMove = ttEntry.move;

            MovePicker picker(*searcher.tables, board, ttMove, ply,  ss, false, board.isCheck());

                        uint64_t nodes = 0;
            Move m;
            uint64_t pinned = board.getKingBlockers()[board.getSideToMove()] & board.getOccupancy()[board.getSideToMove()];
            uint64_t checkers = board.getCheckersBB();

            if (depth == 1) {
                while ((m = picker.nextMove()).getData() != 0) {
                    if (board.isLegalFast(m, pinned, checkers)) nodes++;
                }
                return nodes;
            }

            while ((m = picker.nextMove()).getData() != 0) {
                if (!board.isLegalFast(m, pinned, checkers)) continue;
                GameState st;
                board.makeMove(m, st);
                nodes += runMPerftHelper(searcher, board, depth - 1, ply + 1);
                board.unmakeMove(m);
            }
            return nodes;
        }

        void executeDivide(UCIHandler& handler, std::istringstream& ss) {
            std::string token;
            ss >> token;
            if (token.empty()) return;
            int depth = std::stoi(token);
            
            MoveList moves;
            MoveGen::generateLegalMoves(handler.board, moves);
            uint64_t total = 0;

            for (int i = 0; i < moves.size(); i++) {
                GameState st;
                handler.board.makeMove(moves[i], st);
                uint64_t n = runPerftHelper(handler.board, depth - 1);
                handler.board.unmakeMove(moves[i]);
                std::cout << moves[i].toString() << ": " << n << std::endl;
                total += n;
            }
            std::cout << "Nodes: " << total << std::endl;
        }
        void executeMDivide(UCIHandler& handler, std::istringstream& ss) {
            std::string token;
            ss >> token;
            if (token.empty()) return;
            int depth = std::stoi(token);
            
            MoveList moves;
            MoveGen::generateAllMoves(handler.board, moves);
            uint64_t total = 0;
            uint64_t pinned = handler.board.getKingBlockers()[handler.board.getSideToMove()] & handler.board.getOccupancy()[handler.board.getSideToMove()];
            uint64_t checkers = handler.board.getCheckersBB();

            for (int i = 0; i < moves.size(); i++) {
                if (handler.board.isLegalFast(moves[i], pinned, checkers)) {
                    GameState st;
                    handler.board.makeMove(moves[i], st);
                    uint64_t n = runPerftHelper(handler.board, depth - 1);
                    handler.board.unmakeMove(moves[i]);
                    std::cout << moves[i].toString() << ": " << n << std::endl;
                    total += n;
                }
            }
            std::cout << "Nodes: " << total << std::endl;
        }

        void executePerft(UCIHandler& handler, std::istringstream& ss) {
            std::string token;
            ss >> token;
            if (token.empty()) {
                std::cout << "Error: perft requires a depth argument." << std::endl;
                return;
            }
            int depth = std::stoi(token);
            uint64_t nodes = runPerftHelper(handler.board, depth);
            std::cout << "Nodes: " << nodes << std::endl;
        }

        void executeMPerft(UCIHandler& handler, std::istringstream& ss) {
            std::string token;
            ss >> token;
            if (token.empty()) {
                std::cout << "Error: mperft requires a depth argument." << std::endl;
                return;
            }
            int depth = std::stoi(token);
            uint64_t nodes = runMPerftHelper(handler.searcher, handler.board, depth, 0);
            std::cout << "Nodes: " << nodes << std::endl;
        }
    }
}
