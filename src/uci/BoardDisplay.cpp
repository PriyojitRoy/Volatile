#include "uci/BoardDisplay.hpp"
#include <iostream>
#include <cctype>

namespace VEngine {

void printBoard(const Board& board) {
        std::cout << "\n";
        for (int r = 7; r >= 0; r--) {
            std::cout << r + 1 << "  ";
            for (int f = 0; f < 8; f++) {
                int sq = r * 8 + f;
                int p = board.getPieceAt(sq);
                if (p == None) std::cout << ". ";
                else {
                    char c = "pnbrqk"[p];
                    if (board.getOccupancy()[White] & (1ULL << sq)) std::cout << (char)toupper(c) << " ";
                    else std::cout << (char)tolower(c) << " ";
                }
            }
            std::cout << "\n";
        }
        std::cout << "   a b c d e f g h\n\n";
    }

}
