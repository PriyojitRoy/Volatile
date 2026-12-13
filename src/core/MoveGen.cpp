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

#include "core/MoveGen.hpp"

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"

namespace VEngine {

    void MoveGen::generateAllMoves(const Board& board, MoveList& moveList) {
        moveList.reset();
        uint64_t targetMask = ~board.getOccupancy()[board.getSideToMove()];
        int us = board.getSideToMove();
        
        generatePawnMoves(board, moveList, board.getPieces(Pawn, us), targetMask, 0ULL, 0ULL);
        generateKnightMoves(board, moveList, board.getPieces(Knight, us), targetMask);
        generateBishopMoves(board, moveList, board.getPieces(Bishop, us), targetMask);
        generateRookMoves(board, moveList, board.getPieces(Rook, us), targetMask);
        generateQueenMoves(board, moveList, board.getPieces(Queen, us), targetMask);
        generateKingMoves(board, moveList, targetMask, false);
        generateCastlingMoves(board, moveList, false);
    }

    void MoveGen::generateLegalMoves(const Board& board, MoveList& moveList) {
        moveList.reset();
        int us = board.getSideToMove();
        uint64_t checkers = board.getCheckersBB();
        uint64_t pinned = board.getKingBlockers()[us] & board.getOccupancy()[us];
        
        uint64_t targetMask = ~board.getOccupancy()[us];
        generateKingMoves(board, moveList, targetMask, true); // true = strictlyLegal
        
        if (checkers & (checkers - 1)) {
            // Double check: Only king moves are legal
            return;
        }
        
        if (checkers) {
            int checkerSq = Bitboard::getLsb(checkers);
            targetMask = (1ULL << checkerSq) | Bitboard::betweenBB[board.getKingSquare(us)][checkerSq];
        }
        
        uint64_t unpinned = board.getOccupancy()[us] & ~pinned;
        
        generatePawnMoves(board, moveList, board.getPieces(Pawn, us) & unpinned, targetMask, pinned, checkers);
        generateKnightMoves(board, moveList, board.getPieces(Knight, us) & unpinned, targetMask);
        generateBishopMoves(board, moveList, board.getPieces(Bishop, us) & unpinned, targetMask);
        generateRookMoves(board, moveList, board.getPieces(Rook, us) & unpinned, targetMask);
        generateQueenMoves(board, moveList, board.getPieces(Queen, us) & unpinned, targetMask);
        
        if (!checkers) {
            generateCastlingMoves(board, moveList, true); // true = strictlyLegal
        }
        
        // Pinned pieces
        uint64_t p = pinned;
        int kingSq = board.getKingSquare(us);
        while (p) {
            int sq = Bitboard::getLsb(p);
            uint64_t rayMask = Bitboard::lineBB[kingSq][sq] & targetMask;
            
            int piece = board.getPieceAt(sq);
            if (piece == Pawn) {
                generatePawnMoves(board, moveList, 1ULL << sq, rayMask, pinned, checkers);
            } else if (piece == Bishop) {
                generateBishopMoves(board, moveList, 1ULL << sq, rayMask);
            } else if (piece == Rook) {
                generateRookMoves(board, moveList, 1ULL << sq, rayMask);
            } else if (piece == Queen) {
                generateQueenMoves(board, moveList, 1ULL << sq, rayMask);
            }
            Bitboard::popLsb(p);
        }
    }

    void MoveGen::generatePawnMoves(const Board& board, MoveList& moveList, uint64_t pawns, uint64_t targetMask, uint64_t pinned, uint64_t checkers) {
        int us = board.getSideToMove();
        int them = 1 - us;
        
        uint64_t enemies = board.getOccupancy()[them];
        uint64_t empty = ~board.getAllPieces();
        
        int up = (us == White) ? 8 : -8;
        int promRankStart = (us == White) ? 56 : 0;
        int promRankEnd   = (us == White) ? 63 : 7;
        
        uint64_t singlePush = (us == White) ? (pawns << 8) : (pawns >> 8);
        singlePush &= empty;

        uint64_t pushes = singlePush & targetMask; // Apply targetMask
        while (pushes) {
            int to = Bitboard::getLsb(pushes);
            int from = to - up;
            if (to >= promRankStart && to <= promRankEnd) {
                moveList.add(Move(from, to, PromotionQueen));
                moveList.add(Move(from, to, PromotionRook));
                moveList.add(Move(from, to, PromotionBishop));
                moveList.add(Move(from, to, PromotionKnight));
            } else {
                moveList.add(Move(from, to, Quiet));
            }
            Bitboard::popLsb(pushes);
        }

        // Check start rank specifically: Rank 2 for White (8-15), Rank 7 for Black (48-55)
        if (us == White) {
            uint64_t rank2Pawns = pawns & 0x000000000000FF00ULL;
            uint64_t doublePush = (rank2Pawns << 8) & empty; // First step
            doublePush = (doublePush << 8) & empty;         // Second step
            doublePush &= targetMask; // Apply targetMask
            while (doublePush) {
                int to = Bitboard::getLsb(doublePush);
                moveList.add(Move(to - 16, to, DoublePawnPush));
                Bitboard::popLsb(doublePush);
            }
        } else {
            uint64_t rank7Pawns = pawns & 0x00FF000000000000ULL;
            uint64_t doublePush = (rank7Pawns >> 8) & empty;
            doublePush = (doublePush >> 8) & empty;
            doublePush &= targetMask; // Apply targetMask
            while (doublePush) {
                int to = Bitboard::getLsb(doublePush);
                moveList.add(Move(to + 16, to, DoublePawnPush));
                Bitboard::popLsb(doublePush);
            }
        }

        //Check for En Passant
        uint64_t epBit = (board.getEnPassantSq() != SqNone) ? (1ULL << board.getEnPassantSq()) : 0ULL;

        if (us == White) {
            // Left Capture (+7)
            uint64_t capLeft = (pawns & notAFile) << 7;
            uint64_t hitsLeft = capLeft & ((enemies & targetMask) | epBit);
            while (hitsLeft) {
                int to = Bitboard::getLsb(hitsLeft);
                int from = to - 7;
                if (to == board.getEnPassantSq()) {
                    Move ep = Move(from, to, EpCapture);
                    if (board.isLegalFast(ep, pinned, checkers)) moveList.add(ep);
                }
                else if (to >= 56) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsLeft);
            }
            // Right Capture (+9)
            uint64_t capRight = (pawns & notHFile) << 9;
            uint64_t hitsRight = capRight & ((enemies & targetMask) | epBit);
            while (hitsRight) {
                int to = Bitboard::getLsb(hitsRight);
                int from = to - 9;
                if (to == board.getEnPassantSq()) {
                    Move ep = Move(from, to, EpCapture);
                    if (board.isLegalFast(ep, pinned, checkers)) moveList.add(ep);
                }
                else if (to >= 56) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsRight);
            }
        } else {
            // Black Left Capture (-9)
            uint64_t capLeft = (pawns & notAFile) >> 9;
            uint64_t hitsLeft = capLeft & ((enemies & targetMask) | epBit);
            while (hitsLeft) {
                int to = Bitboard::getLsb(hitsLeft);
                int from = to + 9;
                if (to == board.getEnPassantSq()) {
                    Move ep = Move(from, to, EpCapture);
                    if (board.isLegalFast(ep, pinned, checkers)) moveList.add(ep);
                }
                else if (to <= 7) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsLeft);
            }
            // Black Right Capture (-7)
            uint64_t capRight = (pawns & notHFile) >> 7;
            uint64_t hitsRight = capRight & ((enemies & targetMask) | epBit);
            while (hitsRight) {
                int to = Bitboard::getLsb(hitsRight);
                int from = to + 7;
                if (to == board.getEnPassantSq()) {
                    Move ep = Move(from, to, EpCapture);
                    if (board.isLegalFast(ep, pinned, checkers)) moveList.add(ep);
                }
                else if (to <= 7) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsRight);
            }
        }
    }

    void MoveGen::addPromotions(int from, int to, MoveList& moves, bool capture) {
        if (capture) {
            moves.add(Move(from, to, PromotionQueenCapture));
            moves.add(Move(from, to, PromotionRookCapture));
            moves.add(Move(from, to, PromotionBishopCapture));
            moves.add(Move(from, to, PromotionKnightCapture));
        } else {
            moves.add(Move(from, to, PromotionQueen));
            moves.add(Move(from, to, PromotionRook));
            moves.add(Move(from, to, PromotionBishop));
            moves.add(Move(from, to, PromotionKnight));
        }
    }
   
    
    // Piece Moves (Simplified using Bitboard Lookups)
    
    void MoveGen::generateKnightMoves(const Board& board, MoveList& moveList, uint64_t knights, uint64_t targetMask) {
        while (knights) {
            int from = Bitboard::getLsb(knights);
            uint64_t attacks = Bitboard::getKnightAttacks(from) & targetMask;
            
            while (attacks) {
                int to = Bitboard::getLsb(attacks);
                bool capture = board.getOccupancy()[1 - board.getSideToMove()] & (1ULL << to);
                moveList.add(Move(from, to, capture ? Capture : Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(knights);
        }
    }

    void MoveGen::generateKingMoves(const Board& board, MoveList& moveList, uint64_t targetMask, bool strictlyLegal) {
        uint64_t king = board.getPieces(King, board.getSideToMove());
        if (king) {
            int from = Bitboard::getLsb(king);
            uint64_t attacks = Bitboard::getKingAttacks(from) & targetMask;
            
            while (attacks) {
                int to = Bitboard::getLsb(attacks);
                bool capture = board.getOccupancy()[1 - board.getSideToMove()] & (1ULL << to);
                
                if (!strictlyLegal) {
                    moveList.add(Move(from, to, capture ? Capture : Quiet));
                } else {
                    uint64_t occ = (board.getOccupancy()[Both] ^ (1ULL << from)) & ~(1ULL << to);
                    uint64_t enemyOcc = board.getOccupancy()[1 - board.getSideToMove()] & ~(1ULL << to);
                    if (!board.isSquareAttacked(to, 1 - board.getSideToMove(), occ, enemyOcc)) {
                        moveList.add(Move(from, to, capture ? Capture : Quiet));
                    }
                }
                Bitboard::popLsb(attacks);
            }
        }
    }

    void MoveGen::generateBishopMoves(const Board& board, MoveList& moveList, uint64_t bishops, uint64_t targetMask) {
        uint64_t occ = board.getAllPieces();
        
        while (bishops) {
            int from = Bitboard::getLsb(bishops);
            uint64_t attacks = Bitboard::getBishopAttacks(from, occ) & targetMask;
            
            while (attacks) {
                int to = Bitboard::getLsb(attacks);
                bool capture = board.getOccupancy()[1 - board.getSideToMove()] & (1ULL << to);
                moveList.add(Move(from, to, capture ? Capture : Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(bishops);
        }
    }

    void MoveGen::generateRookMoves(const Board& board, MoveList& moveList, uint64_t rooks, uint64_t targetMask) {
        uint64_t occ = board.getAllPieces();
        
        while (rooks) {
            int from = Bitboard::getLsb(rooks);
            uint64_t attacks = Bitboard::getRookAttacks(from, occ) & targetMask;
            
            while (attacks) {
                int to = Bitboard::getLsb(attacks);
                bool capture = board.getOccupancy()[1 - board.getSideToMove()] & (1ULL << to);
                moveList.add(Move(from, to, capture ? Capture : Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(rooks);
        }
    }

    void MoveGen::generateQueenMoves(const Board& board, MoveList& moveList, uint64_t queens, uint64_t targetMask) {
        uint64_t occ = board.getAllPieces();
        
        while (queens) {
            int from = Bitboard::getLsb(queens);
            uint64_t attacks = (Bitboard::getBishopAttacks(from, occ) | Bitboard::getRookAttacks(from, occ)) & targetMask;
            
            while (attacks) {
                int to = Bitboard::getLsb(attacks);
                bool capture = board.getOccupancy()[1 - board.getSideToMove()] & (1ULL << to);
                moveList.add(Move(from, to, capture ? Capture : Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(queens);
        }
    }

    void MoveGen::generateCastlingMoves(const Board& board, MoveList& moveList, bool strictlyLegal) {
        uint64_t occ = board.getAllPieces();
        
        if (board.getSideToMove() == White) {
            // White King Side 
            if ((board.getCastlingRights() & CastlingWhiteKingSide) && 
                !Bitboard::getBit(occ, SqF1) && !Bitboard::getBit(occ, SqG1)) {
                if (!strictlyLegal || (!board.isSquareAttacked(SqE1, Black) && !board.isSquareAttacked(SqF1, Black) && !board.isSquareAttacked(SqG1, Black)))
                    moveList.add(Move(SqE1, SqG1, KingCastle));
            }
            // White Queen Side 
            if ((board.getCastlingRights() & CastlingWhiteQueenSide) && 
                !Bitboard::getBit(occ, SqD1) && !Bitboard::getBit(occ, SqC1) && !Bitboard::getBit(occ, SqB1)) {
                if (!strictlyLegal || (!board.isSquareAttacked(SqE1, Black) && !board.isSquareAttacked(SqD1, Black) && !board.isSquareAttacked(SqC1, Black)))
                    moveList.add(Move(SqE1, SqC1, QueenCastle));
            }
        } else {
            // Black King Side 
            if ((board.getCastlingRights() & CastlingBlackKingSide) && 
                !Bitboard::getBit(occ, SqF8) && !Bitboard::getBit(occ, SqG8)) {
                if (!strictlyLegal || (!board.isSquareAttacked(SqE8, White) && !board.isSquareAttacked(SqF8, White) && !board.isSquareAttacked(SqG8, White)))
                    moveList.add(Move(SqE8, SqG8, KingCastle));
            }
            // Black Queen Side 
            if ((board.getCastlingRights() & CastlingBlackQueenSide) && 
                !Bitboard::getBit(occ, SqD8) && !Bitboard::getBit(occ, SqC8) && !Bitboard::getBit(occ, SqB8)) {
                if (!strictlyLegal || (!board.isSquareAttacked(SqE8, White) && !board.isSquareAttacked(SqD8, White) && !board.isSquareAttacked(SqC8, White)))
                    moveList.add(Move(SqE8, SqC8, QueenCastle));
            }
        }
    }
    void MoveGen::generateCaptures(const Board& board, MoveList& moveList) {
        moveList.reset();
        int us = board.getSideToMove();
        int them = 1 - us;
        uint64_t enemies = board.getOccupancy()[them];
        uint64_t empty = ~board.getAllPieces();
        uint64_t occ = board.getAllPieces();

        uint64_t pawns = board.getPieces(Pawn, us);
        int up = (us == White) ? 8 : -8;
        
        uint64_t singlePush = (us == White) ? (pawns << 8) : (pawns >> 8);
        singlePush &= empty;
        uint64_t promPushes = singlePush & ((us == White) ? 0xFF00000000000000ULL : 0x00000000000000FFULL);
        while(promPushes) {
            int to = Bitboard::getLsb(promPushes);
            moveList.add(Move(to - up, to, PromotionQueen));
            moveList.add(Move(to - up, to, PromotionRook));
            moveList.add(Move(to - up, to, PromotionBishop));
            moveList.add(Move(to - up, to, PromotionKnight));
            Bitboard::popLsb(promPushes);
        }

        const uint64_t notAFile = 0xFEFEFEFEFEFEFEFEULL;
        const uint64_t notHFile = 0x7F7F7F7F7F7F7F7FULL;
        uint64_t epBit = (board.getEnPassantSq() != SqNone) ? (1ULL << board.getEnPassantSq()) : 0ULL;

        if (us == White) {
            uint64_t capLeft = (pawns & notAFile) << 7;
            uint64_t hitsLeft = capLeft & (enemies | epBit);
            while (hitsLeft) {
                int to = Bitboard::getLsb(hitsLeft);
                int from = to - 7;
                if (to == board.getEnPassantSq()) moveList.add(Move(from, to, EpCapture));
                else if (to >= 56) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsLeft);
            }
            uint64_t capRight = (pawns & notHFile) << 9;
            uint64_t hitsRight = capRight & (enemies | epBit);
            while (hitsRight) {
                int to = Bitboard::getLsb(hitsRight);
                int from = to - 9;
                if (to == board.getEnPassantSq()) moveList.add(Move(from, to, EpCapture));
                else if (to >= 56) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsRight);
            }
        } else {
            uint64_t capLeft = (pawns & notAFile) >> 9;
            uint64_t hitsLeft = capLeft & (enemies | epBit);
            while (hitsLeft) {
                int to = Bitboard::getLsb(hitsLeft);
                int from = to + 9;
                if (to == board.getEnPassantSq()) moveList.add(Move(from, to, EpCapture));
                else if (to <= 7) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsLeft);
            }
            uint64_t capRight = (pawns & notHFile) >> 7;
            uint64_t hitsRight = capRight & (enemies | epBit);
            while (hitsRight) {
                int to = Bitboard::getLsb(hitsRight);
                int from = to + 7;
                if (to == board.getEnPassantSq()) moveList.add(Move(from, to, EpCapture));
                else if (to <= 7) addPromotions(from, to, moveList, true);
                else moveList.add(Move(from, to, Capture));
                Bitboard::popLsb(hitsRight);
            }
        }

        uint64_t knights = board.getPieces(Knight, us);
        while (knights) {
            int from = Bitboard::getLsb(knights);
            uint64_t attacks = Bitboard::getKnightAttacks(from) & enemies; 
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Capture));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(knights);
        }

        uint64_t bishops = board.getPieces(Bishop, us);
        while (bishops) {
            int from = Bitboard::getLsb(bishops);
            uint64_t attacks = Bitboard::getBishopAttacks(from, occ) & enemies;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Capture));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(bishops);
        }

        uint64_t rooks = board.getPieces(Rook, us);
        while (rooks) {
            int from = Bitboard::getLsb(rooks);
            uint64_t attacks = Bitboard::getRookAttacks(from, occ) & enemies;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Capture));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(rooks);
        }

        uint64_t queens = board.getPieces(Queen, us);
        while (queens) {
            int from = Bitboard::getLsb(queens);
            uint64_t attacks = (Bitboard::getBishopAttacks(from, occ) | Bitboard::getRookAttacks(from, occ)) & enemies;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Capture));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(queens);
        }

        uint64_t king = board.getPieces(King, us);
        if (king) {
            int from = Bitboard::getLsb(king);
            uint64_t attacks = Bitboard::getKingAttacks(from) & enemies;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Capture));
                Bitboard::popLsb(attacks);
            }
        }
    }
    void MoveGen::generateQuiets(const Board& board, MoveList& moveList) {
        moveList.reset();
        int us = board.getSideToMove();
        uint64_t empty = ~board.getAllPieces();
        uint64_t occ = board.getAllPieces();

        uint64_t pawns = board.getPieces(Pawn, us);
        int up = (us == White) ? 8 : -8;
        
        // Single pushes (non-promotions)
        uint64_t singlePush = (us == White) ? (pawns << 8) : (pawns >> 8);
        singlePush &= empty;
        uint64_t promPushes = singlePush & ((us == White) ? 0xFF00000000000000ULL : 0x00000000000000FFULL);
        while(promPushes) {
            int to = Bitboard::getLsb(promPushes);
            moveList.add(Move(to - up, to, PromotionQueen));
            moveList.add(Move(to - up, to, PromotionRook));
            moveList.add(Move(to - up, to, PromotionBishop));
            moveList.add(Move(to - up, to, PromotionKnight));
            Bitboard::popLsb(promPushes);
        }

        uint64_t normalPushes = singlePush & ~((us == White) ? 0xFF00000000000000ULL : 0x00000000000000FFULL);
        while(normalPushes) {
            int to = Bitboard::getLsb(normalPushes);
            moveList.add(Move(to - up, to, Quiet));
            Bitboard::popLsb(normalPushes);
        }
        
        // Double pushes
        uint64_t doublePush = (us == White) ? ((singlePush & 0x0000000000FF0000ULL) << 8) : ((singlePush & 0x0000FF0000000000ULL) >> 8);
        doublePush &= empty;
        while(doublePush) {
            int to = Bitboard::getLsb(doublePush);
            moveList.add(Move(to - up * 2, to, DoublePawnPush));
            Bitboard::popLsb(doublePush);
        }

        uint64_t knights = board.getPieces(Knight, us);
        while (knights) {
            int from = Bitboard::getLsb(knights);
            uint64_t attacks = Bitboard::getKnightAttacks(from) & empty; 
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(knights);
        }

        uint64_t bishops = board.getPieces(Bishop, us);
        while (bishops) {
            int from = Bitboard::getLsb(bishops);
            uint64_t attacks = Bitboard::getBishopAttacks(from, occ) & empty;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(bishops);
        }

        uint64_t rooks = board.getPieces(Rook, us);
        while (rooks) {
            int from = Bitboard::getLsb(rooks);
            uint64_t attacks = Bitboard::getRookAttacks(from, occ) & empty;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(rooks);
        }

        uint64_t queens = board.getPieces(Queen, us);
        while (queens) {
            int from = Bitboard::getLsb(queens);
            uint64_t attacks = (Bitboard::getBishopAttacks(from, occ) | Bitboard::getRookAttacks(from, occ)) & empty;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Quiet));
                Bitboard::popLsb(attacks);
            }
            Bitboard::popLsb(queens);
        }

        uint64_t king = board.getPieces(King, us);
        if (king) {
            int from = Bitboard::getLsb(king);
            uint64_t attacks = Bitboard::getKingAttacks(from) & empty;
            while (attacks) {
                moveList.add(Move(from, Bitboard::getLsb(attacks), Quiet));
                Bitboard::popLsb(attacks);
            }
        }
        
        generateCastlingMoves(board, moveList);
    }
}
