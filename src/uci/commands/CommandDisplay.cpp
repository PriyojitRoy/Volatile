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
#include "uci/BoardDisplay.hpp"
#include "uci/UCIHandler.hpp"
#include "uci/commands/Commands.hpp"

namespace VEngine {
    namespace Commands {
        
        static std::string generateFen(const Board& board) {
            std::string fen = "";
            for (int r = 7; r >= 0; r--) {
                int empty = 0;
                for (int f = 0; f < 8; f++) {
                    int sq = r * 8 + f;
                    int p = board.getPieceAt(sq);
                    if (p == None) {
                        empty++;
                    } else {
                        if (empty > 0) {
                            fen += std::to_string(empty);
                            empty = 0;
                        }
                        char c = "pnbrqk"[p];
                        if (board.getOccupancy()[White] & (1ULL << sq)) fen += (char)toupper(c);
                        else fen += c;
                    }
                }
                if (empty > 0) fen += std::to_string(empty);
                if (r > 0) fen += "/";
            }
            
            fen += (board.getSideToMove() == White) ? " w " : " b ";
            
            std::string castling = "";
            if (board.getCastlingRights() & CastlingWhiteKingSide) castling += "K";
            if (board.getCastlingRights() & CastlingWhiteQueenSide) castling += "Q";
            if (board.getCastlingRights() & CastlingBlackKingSide) castling += "k";
            if (board.getCastlingRights() & CastlingBlackQueenSide) castling += "q";
            if (castling.empty()) castling = "-";
            fen += castling + " ";
            
            if (board.getEnPassantSq() != SqNone) {
                char file = 'a' + (board.getEnPassantSq() % 8);
                char rank = '1' + (board.getEnPassantSq() / 8);
                fen += file;
                fen += rank;
            } else {
                fen += "-";
            }
            
            fen += " " + std::to_string(board.getHalfMoveClock());
            fen += " " + std::to_string(board.getFullMoveNumber());
            
            return fen;
        }

        void executeDisplay(UCIHandler& handler, std::istringstream& /*ss*/) {
            printBoard(handler.board); 
            std::cout << "Side to move: " << (handler.board.getSideToMove() == White ? "White" : "Black") << "\n";
            std::cout << "Zobrist Key:  " << std::hex << handler.board.getZorbitKey() << std::dec << "\n";
            std::cout << "Game Phase:   " << handler.board.getEvalState().phase << "\n";
            std::cout << "FEN:          " << generateFen(handler.board) << "\n" << std::endl;
        }
    }
}
