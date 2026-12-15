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

#include "search/MovePicker.hpp"

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Constants.hpp"
#include "core/Move.hpp"
#include "core/MoveGen.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/See.hpp"

namespace VEngine {

    bool MovePicker::isPseudoLegal(Move m) {
        int from = m.getFrom();
        int to = m.getTo();
        int piece = board.getPieceAt(from);
        int target = board.getPieceAt(to);
        int us = board.getSideToMove();

        if (piece == None || target == King) return false;
        if (!Bitboard::getBit(board.getOccupancy()[us], from)) return false;
        if (Bitboard::getBit(board.getOccupancy()[us], to)) return false;

        int flags = m.getFlags();
        if (flags == 6 || flags == 7) return false;
        if (flags == DoublePawnPush && piece != Pawn) return false;
        if ((flags == KingCastle || flags == QueenCastle) && piece != King) return false;
        if (piece == Pawn && (to / 8 == 0 || to / 8 == 7) && !m.isPromotion()) return false;
        bool isCapture = (flags == 4 || (flags >= 12 && flags <= 15));
        bool isEP = (flags == 5);
        bool isPromo = (flags >= 8);
        bool isQuiet = (flags <= 3 || (flags >= 8 && flags <= 11));

        if (isCapture && target == None) return false;
        if (isQuiet && target != None) return false;

        if (isEP) {
            if (target != None || to != board.getEnPassantSq()) return false;
            if (piece != Pawn) return false;
        }

        if (isPromo) {
            if (piece != Pawn) return false;
            int promoRank = (us == White) ? 7 : 0;
            if (to / 8 != promoRank) return false;
        }

        uint64_t occ = board.getOccupancy()[Both];
        if (flags == 2) { // KingCastle
            if (piece != King || target != None) return false;
            if (us == White) {
                if (from != 4 || to != 6 || !(board.getCastlingRights() & CastlingWhiteKingSide)) return false;
                if (Bitboard::getBit(occ, 5)) return false; // F1
            } else {
                if (from != 60 || to != 62 || !(board.getCastlingRights() & CastlingBlackKingSide)) return false;
                if (Bitboard::getBit(occ, 61)) return false; // F8
            }
        } else if (flags == 3) { // QueenCastle
            if (piece != King || target != None) return false;
            if (us == White) {
                if (from != 4 || to != 2 || !(board.getCastlingRights() & CastlingWhiteQueenSide)) return false;
                if (Bitboard::getBit(occ, 1) || Bitboard::getBit(occ, 3)) return false; // B1, D1
            } else {
                if (from != 60 || to != 58 || !(board.getCastlingRights() & CastlingBlackQueenSide)) return false;
                if (Bitboard::getBit(occ, 57) || Bitboard::getBit(occ, 59)) return false; // B8, D8
            }
        }
        if (piece == Pawn) {
            int dir = (us == White) ? 8 : -8;
            if (isCapture || isEP) {
                uint64_t attacks = Bitboard::getPawnAttacks(from, us);
                if (!Bitboard::getBit(attacks, to)) return false;
            } else {
                if (to == from + dir) {
                    if (flags == DoublePawnPush) return false;
                    if (target != None) return false;
                } else if (to == from + 2 * dir) {
                    if (flags != 1) return false;
                    if (target != None || Bitboard::getBit(occ, from + dir)) return false;
                    if (us == White && from / 8 != 1) return false;
                    if (us == Black && from / 8 != 6) return false;
                } else {
                    return false;
                }
            }
        } else if (piece == Knight) {
            if (!Bitboard::getBit(Bitboard::getKnightAttacks(from), to)) return false;
        } else if (piece == Bishop) {
            if (!Bitboard::getBit(Bitboard::getBishopAttacks(from, occ), to)) return false;
        } else if (piece == Rook) {
            if (!Bitboard::getBit(Bitboard::getRookAttacks(from, occ), to)) return false;
        } else if (piece == Queen) {
            if (!Bitboard::getBit(Bitboard::getQueenAttacks(from, occ), to)) return false;
        } else if (piece == King) {
            if (flags != 2 && flags != 3) {
                if (!Bitboard::getBit(Bitboard::getKingAttacks(from), to)) return false;
            }
        }

        return true;
    }

    MovePicker::MovePicker(HistoryTables& tables, Board& board, Move ttMove, int ply, Stack* ss, bool qSearch, bool inCheck)
     : tables(tables), board(board), ttMove(ttMove), ply(ply), ss(ss), qSearch(qSearch), inCheck(inCheck), currentIndex(0), numBadCaptures(0),
     badCaptureIndex(0), stage(MovePickerStage::TT_MOVE) {

        this->killers[0] = tables.killers[ply][0];
        this->killers[1] = tables.killers[ply][1];
    }

    void MovePicker::scoreCaptures() {
        const auto& pieceValues = SEE_VALUES;
        const int BAD_CAPTURE_SCORE = 600000;

        for (int i = currentIndex; i < moves.size(); i++) {
            Move m = moves[i];
            int score = 0;
            seeScores[i] = INF;

            if (inCheck && !m.isCapture() && !m.isPromotion()) {
                scores[i] = tables.quietEntry(board.getSideToMove(), ss->threats.all, m);
                continue;
            }

            int victim = m.isEnPassant() ? Pawn : board.getPieceAt(m.getTo());
            int attacker = board.getPieceAt(m.getFrom());
            int vVal = (victim != None) ? pieceValues[victim] : pieceValues[Pawn];
            int aVal = (attacker != None) ? pieceValues[attacker] : 0;

            if (m.isPromotion()) {
                score = PROMOTION_BONUS + pieceValues[(m.getFlags() & 3) + 1] + vVal;
            } else {
                if (vVal < aVal && (seeScores[i] = see(board, m)) < 0) {
                    score = BAD_CAPTURE_SCORE + (vVal * VICTIM_VALUE_MULTIPLIER) - aVal;
                } else {
                    score = BASE_CAPTURE_SCORE + (vVal * VICTIM_VALUE_MULTIPLIER) - aVal;
                }
            }

            if (m.isCapture())
                score += tables.captureEntry(board, m) / std::max(1, CAPTURE_HISTORY_DIVISOR);

            scores[i] = score;
        }
    }

    // Squares where a piece of type `piece` is attacked by a cheaper enemy piece.
    static uint64_t dangerFor(const Threats& threats, int piece) {
        switch (piece) {
            case Knight:
            case Bishop: return threats.pawns;
            case Rook: return threats.minors;
            case Queen: return threats.rooks;
            default: return 0;
        }
    }

    void MovePicker::scoreQuiets() {
        for (int i = currentIndex; i < moves.size(); i++) {
            Move m = moves[i];
            seeScores[i] = INF;
            int score = tables.quietEntry(board.getSideToMove(), ss->threats.all, m);
            const int piece = board.getPieceAt(m.getFrom());
            if (const uint64_t danger = dangerFor(ss->threats, piece)) {
                if (Bitboard::getBit(danger, m.getFrom())) score += THREAT_ESCAPE_BONUS[piece];
                if (Bitboard::getBit(danger, m.getTo())) score -= THREAT_ESCAPE_BONUS[piece];
            }
            Move ownPrev = (ss - 2)->currentMove;
            if (ownPrev.getData() != 0)
                score += tables.contHistory2[board.getSideToMove()][(ss - 2)->movedPieceIndex][ownPrev.getTo()][board.getPieceAt(m.getFrom())][m.getTo()];
            Move prevM = (ss - 1)->currentMove;
            if (prevM.getData() != 0) {
                int prevPiece = (ss - 1)->movedPieceIndex;
                int curPiece = board.getPieceAt(m.getFrom());
                score += tables.contHistory[board.getSideToMove()][prevPiece][prevM.getTo()][curPiece][m.getTo()];
                if (ply > 0 && tables.plyMoves[ply - 1].getData() != 0) {
                    int prevP = board.getPieceAt(tables.plyMoves[ply - 1].getTo());
                    if (prevP != None && tables.counterMoves[prevP][tables.plyMoves[ply - 1].getTo()] == m) {
                        score += COUNTER_MOVE_SCORE;
                    }
                }
            }
            scores[i] = score;
        }
    }

    Move MovePicker::selectBest(int startIdx) {
        int best_idx = startIdx;
        for (int j = startIdx + 1; j < moves.size(); j++) {
            if (scores[j] > scores[best_idx]) {
                best_idx = j;
            }
        }

        Move tmpM = moves[startIdx];
        moves.moves[startIdx] = moves[best_idx];
        moves.moves[best_idx] = tmpM;

        int tmpS = scores[startIdx];
        scores[startIdx] = scores[best_idx];
        scores[best_idx] = tmpS;

        std::swap(seeScores[startIdx], seeScores[best_idx]);
        return moves[startIdx];
    }

    int MovePicker::seeScore() {
        if (lastSee == INF) lastSee = see(board, lastMove);
        return lastSee;
    }

    bool MovePicker::seeAtLeast(int threshold) {
        return (nonnegative && threshold <= 0) || seeScore() >= threshold;
    }

    Move MovePicker::nextMove() {
        lastSee = INF;
        nonnegative = false;
        while (stage != MovePickerStage::DONE) {
            switch (stage) {
                case MovePickerStage::TT_MOVE:
                    stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    if (ttMove.getData() != 0 && isPseudoLegal(ttMove)) {
                        return lastMove = ttMove;
                    }
                    break;

                case MovePickerStage::GEN_CAPTURES:
                    if (inCheck) {
                        MoveGen::generateAllMoves(board, moves);
                        scoreCaptures();
                        stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    } else {
                        MoveGen::generateCaptures(board, moves);
                        scoreCaptures();
                        stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    }
                    break;

                case MovePickerStage::GOOD_CAPTURES:
                    while (currentIndex < moves.size()) {
                        Move m = selectBest(currentIndex);
                        currentIndex++;
                        if (m == ttMove) continue;

                        if (inCheck && !qSearch && m.getFlags() < FLAG_CAPTURE_MIN && !m.isPromotion()) continue;

                        if (inCheck && qSearch && !m.isCapture() && !m.isPromotion())
                            return lastMove = m;

                        int exchange = seeScores[currentIndex - 1];
                        if (exchange == INF && m.isCapture() && !m.isPromotion()
                            && m.getTo() / 8 != 0 && m.getTo() / 8 != 7) {
                            nonnegative = true;
                            return lastMove = m;
                        }
                        if (exchange == INF) exchange = see(board, m);
                        if (exchange < 0) {
                            badSeeScores[numBadCaptures] = exchange;
                            badCaptures[numBadCaptures++] = m;
                            continue;
                        }
                        lastSee = exchange;
                        return lastMove = m;
                    }
                    stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    break;

                case MovePickerStage::KILLER_1:
                    stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    if (!qSearch && killers[0].getData() != 0 && !(killers[0] == ttMove) && killers[0].getFlags() < FLAG_CAPTURE_MIN && isPseudoLegal(killers[0])) {
                        return lastMove = killers[0];
                    }
                    break;

                case MovePickerStage::KILLER_2:
                    stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    if (!qSearch && killers[1].getData() != 0 && !(killers[1] == ttMove) && !(killers[1] == killers[0]) && killers[1].getFlags() < FLAG_CAPTURE_MIN && isPseudoLegal(killers[1])) {
                        return lastMove = killers[1];
                    }
                    break;

                case MovePickerStage::GEN_QUIETS:
                    if (!qSearch) {
                        if (!inCheck) {
                            moves.reset();
                            MoveGen::generateQuiets(board, moves);
                        }
                        currentIndex = 0;
                        scoreQuiets();
                    }
                    stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    break;

                case MovePickerStage::QUIETS:
                    if (!qSearch) {
                        while (currentIndex < moves.size()) {
                            Move m = selectBest(currentIndex);
                            currentIndex++;
                            if (m == ttMove || m == killers[0] || m == killers[1]) continue;
                            if (m.getFlags() >= FLAG_CAPTURE_MIN || m.isPromotion()) continue;
                            return lastMove = m;
                        }
                    }
                    stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    break;

                case MovePickerStage::BAD_CAPTURES:
                    while (badCaptureIndex < numBadCaptures) {
                        lastSee = badSeeScores[badCaptureIndex];
                        return lastMove = badCaptures[badCaptureIndex++];
                    }
                    stage = static_cast<MovePickerStage>(static_cast<int>(stage) + 1);
                    break;

                case MovePickerStage::DONE:
                    return Move();
            }
        }
        return Move();
    }
}
