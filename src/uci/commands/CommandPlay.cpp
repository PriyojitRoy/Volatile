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
#include "core/Constants.hpp"
#include "core/MoveGen.hpp"
#include "uci/BoardDisplay.hpp"
#include "uci/UCIHandler.hpp"
#include "uci/commands/Commands.hpp"

namespace VEngine {
    namespace Commands {
        void executePlay(UCIHandler& handler, std::istringstream& /*ss*/) {
            std::cout << "--- Interactive Mode Started ---" << std::endl;
            std::cout << "Type moves in format 'e2e4'. Type 'exit' to quit mode." << std::endl;
            
            printBoard(handler.board);

            std::string input;
            while (true) {
                if (handler.board.isThreefoldRepetition()) {
                    std::cout << "Game Draw by 3-fold Repetition!" << std::endl;
                    break;
                }
                if (handler.board.getHalfMoveClock() >= 100) {
                    std::cout << "Game Draw by 50-move rule!" << std::endl;
                    break;
                }
                if (handler.board.isInsufficientMaterial()) {
                    std::cout << "Game Draw by Insufficient Material!" << std::endl;
                    break;
                }

                MoveList humanMoves;
                MoveGen::generateAllMoves(handler.board, humanMoves);
                bool humanHasLegalMove = false;
                
                uint64_t pinned = handler.board.getKingBlockers()[handler.board.getSideToMove()] & handler.board.getOccupancy()[handler.board.getSideToMove()];
                uint64_t checkers = handler.board.getCheckersBB();

                for (int i = 0; i < humanMoves.size(); i++) {
                    if (handler.board.isLegalFast(humanMoves[i], pinned, checkers)) {
                        humanHasLegalMove = true;
                        break;
                    }
                }

                if (!humanHasLegalMove) {
                    if (handler.board.isCheck()) std::cout << "Checkmate! Engine wins." << std::endl;
                    else std::cout << "Stalemate! Draw." << std::endl;
                    break;
                }

                std::cout << "\nYour move (" << (handler.board.getSideToMove() == White ? "White" : "Black") << "): ";
                
                if (!(std::cin >> input)) break; 
                if (input == "exit" || input == "quit") break;

                Move userMove = handler.parseMove(input);
                
                if (userMove.getData() == 0 || !handler.board.isLegalFast(userMove, pinned, checkers)) {
                    std::cout << "Invalid move! Try again." << std::endl;
                    continue; 
                }
                handler.history.makeMove(handler.board, userMove);

                printBoard(handler.board);

                MoveList engineMoves;
                MoveGen::generateAllMoves(handler.board, engineMoves);
                bool engineHasLegalMove = false;
                
                pinned = handler.board.getKingBlockers()[handler.board.getSideToMove()] & handler.board.getOccupancy()[handler.board.getSideToMove()];
                checkers = handler.board.getCheckersBB();
                
                for (int i = 0; i < engineMoves.size(); i++) {
                    if (handler.board.isLegalFast(engineMoves[i], pinned, checkers)) {
                        engineHasLegalMove = true;
                        break;
                    }
                }

                if (!engineHasLegalMove) {
                     if (handler.board.isCheck()) std::cout << "Checkmate! You win!" << std::endl;
                     else std::cout << "Stalemate! Draw." << std::endl;
                     break;
                }

                std::cout << "Engine is thinking..." << std::endl;
                
                Move engineMove = handler.searcher.getBestMove(handler.board, 2000, 2000); 

                if (engineMove.getData() == 0) {
                    std::cout << "Engine resigns (No moves found)." << std::endl;
                    break;
                }

                std::cout << "Engine plays: " << engineMove.toString() << std::endl;
                handler.history.makeMove(handler.board, engineMove);
                printBoard(handler.board);
            }
        }
    }
}
