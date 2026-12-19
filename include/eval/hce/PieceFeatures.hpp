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

#ifndef VENGINE_EVAL_HCE_PIECEFEATURES_H
#define VENGINE_EVAL_HCE_PIECEFEATURES_H

#include "common.h"
#include "core/Bitboard.hpp"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "eval/hce/EvalContext.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include "eval/hce/EndgameFeatures.hpp"
#include "eval/hce/KingFeatures.hpp"
#include "eval/hce/MobilityFeatures.hpp"
#include "eval/hce/PlacementFeatures.hpp"
#include "eval/hce/ThreatFeatures.hpp"

namespace VEngine {

    // Pawns of colour `c` with no enemy pawn ahead of them on their own or an adjacent file.
    inline uint64_t passedPawns(uint64_t ours, uint64_t theirs, int c) {
        constexpr uint64_t FILE_A = 0x0101010101010101ULL, FILE_H = 0x8080808080808080ULL;
        // Every square behind an enemy pawn, as seen from that pawn, on its own file...
        uint64_t span = c == White ? theirs >> 8 : theirs << 8;
        if (c == White) { span |= span >> 8; span |= span >> 16; span |= span >> 32; }
        else            { span |= span << 8; span |= span << 16; span |= span << 32; }
        // ...and on the files next to it.
        span |= ((span << 1) & ~FILE_A) | ((span >> 1) & ~FILE_H);
        return ours & ~span;
    }

    inline EvalContext initContext(const Board& board) {
        EvalContext ctx{board, board.getAllPieces(),
                        {{0}}, {{0}}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};
        for (int c = White; c <= Black; c++) {
            for (int p = Pawn; p <= King; p++) ctx.pieces[c][p] = board.getPieces(p, c);
        }
        ctx.kingSq[White] = Bitboard::getLsb(ctx.pieces[White][King]);
        ctx.kingSq[Black] = Bitboard::getLsb(ctx.pieces[Black][King]);
        ctx.kingInner[White] = KING_INNER_RING[ctx.kingSq[White]];
        ctx.kingInner[Black] = KING_INNER_RING[ctx.kingSq[Black]];
        ctx.kingOuter[White] = KING_OUTER_RING[ctx.kingSq[White]];
        ctx.kingOuter[Black] = KING_OUTER_RING[ctx.kingSq[Black]];
        // The board keeps the side to move's king blockers current; only the other side's are computed.
        const int stm = board.getSideToMove();
        ctx.pinned[stm] = board.getKingBlockers()[stm] & board.getOccupancy()[stm];
        ctx.pinned[1 - stm] = board.getBlockersForKing(1 - stm) & board.getOccupancy()[1 - stm];
        ctx.passed[White] = passedPawns(ctx.pieces[White][Pawn], ctx.pieces[Black][Pawn], White);
        ctx.passed[Black] = passedPawns(ctx.pieces[Black][Pawn], ctx.pieces[White][Pawn], Black);
        return ctx;
    }

    inline uint64_t getPieceAttacks(int pieceType, int sq, uint64_t occ, int color) {
        switch (pieceType) {
            case Pawn:   return Bitboard::getPawnAttacks(sq, color);
            case Knight: return Bitboard::getKnightAttacks(sq);
            case Bishop: return Bitboard::getBishopAttacks(sq, occ);
            case Rook:   return Bitboard::getRookAttacks(sq, occ);
            case Queen:  return Bitboard::getBishopAttacks(sq, occ) | Bitboard::getRookAttacks(sq, occ);
            case King:   return Bitboard::getKingAttacks(sq);
            default:     return 0;
        }
    }

    template<class Sink>
    inline void generateAttacksAndMobility(EvalContext& ctx, Sink& sink) {
        for (int color = White; color <= Black; ++color)
            ctx.pawnAttacks[color] = mobilityPawnAttacks(ctx.pieces[color][Pawn], color);

        for (int color = White; color <= Black; ++color)
            ctx.mobilityArea[color] = safeMobilityArea(ctx.pieces[color][Pawn],
                ctx.pawnAttacks[1 - color], ctx.occ, color)
                & ~ctx.pieces[color][King] & ~ctx.pieces[color][Queen];

        for (int c = White; c <= Black; c++) {
            int them = 1 - c;
            uint64_t enemyOcc = ctx.board.getOccupancy()[them];
            uint64_t kingInner = ctx.kingInner[them];
            uint64_t kingOuter = ctx.kingOuter[them];
            const uint64_t enemyKingZone = kingInner | kingOuter;
            const uint64_t enemyVulnerableRing = kingInner & ~ctx.pawnAttacks[them];

            for (int p = Pawn; p <= King; p++) {
                uint64_t bb = ctx.pieces[c][p];
                while (bb) {
                    int sq = Bitboard::getLsb(bb);
                    Bitboard::popLsb(bb);

                    uint64_t pieceAttacks;
                    if (p == Pawn) {
                        pieceAttacks = Bitboard::getPawnAttacks(sq, c);
                        ctx.pawnAttacks[c] |= pieceAttacks;
                    } else {
                        pieceAttacks = getPieceAttacks(p, sq, ctx.occ, c);
                        // King safety counts attackers with their full (unpinned) attack sets.
                        if (p != King && (pieceAttacks & enemyKingZone)) {
                            ctx.kingAttackers[them]++;
                            ctx.kingAttackUnits[them] += attack_weights[p];
                            ctx.kingPressure[them] |= pieceAttacks & enemyVulnerableRing;
                        }
                        // A pinned piece can only move (and effectively attack) along the pin line.
                        if (p != King && (ctx.pinned[c] & (1ULL << sq)))
                            pieceAttacks &= Bitboard::lineBB[ctx.kingSq[c]][sq];

                        visitPieceActivity(p, pieceAttacks, ctx.mobilityArea[c], kingInner, kingOuter,
                            [&](PieceActivity feature, int index, int count) {
                                const int32_t* raw = nullptr;
                                switch (feature) {
                                    case PieceActivity::Mobility: raw = &mobilities[p - 1][index]; break;
                                    case PieceActivity::Restricted: raw = &restricted_piece_penalty; break;
                                    case PieceActivity::InnerKingZone: raw = &inner_king_zone_attacks[index]; break;
                                    case PieceActivity::OuterKingZone: raw = &outer_king_zone_attacks[index]; break;
                                }

                                sink(*raw, c, count);
                            });
                    }

                    ctx.attacked2[c] |= ctx.allAttacks[c] & pieceAttacks;
                    ctx.attacks[c][p] |= pieceAttacks;
                    ctx.allAttacks[c] |= pieceAttacks;

                    uint64_t activeAttacks = pieceAttacks & enemyOcc;
                    if (activeAttacks) {
                        for (int target = Pawn; target <= King; target++) {
                            if (uint64_t b = activeAttacks & ctx.pieces[them][target]) {
                                int cnt = Bitboard::countBits(b);
                                sink(threats[p][target], c, cnt);
                            }
                        }
                    }
                }
            }
        }
    }

    template<class Sink>
    inline void visitPieceFeatures(EvalContext& ctx, Sink& sink) {
        sink(tempo, ctx.board.getSideToMove(), 1);
        generateAttacksAndMobility(ctx, sink);
        evaluatePassedPawns(ctx, sink);
        evaluatePawnStorm(ctx, sink);
        evaluateKingShelter(ctx, sink);
        evaluateOutposts(ctx, sink);
        evaluatePositionalFeatures(ctx, sink);
        evaluatePiecePlacement(ctx, sink);
        evaluateEndgameTerms(ctx, sink);
        evaluateTrappedPieces(ctx, sink);
        evaluateSpace(ctx, sink);
        evaluateImbalance(ctx, sink);
        evaluateThreatMaps(ctx, sink);
        evaluateAdvancedThreats(ctx, sink);
        evaluateQueenThreats(ctx, sink);
        evaluateKingSafety(ctx, sink);
    }

}

#endif // VENGINE_EVAL_HCE_PIECEFEATURES_H
