#ifndef VENGINE_EVAL_HCE_PIECEFEATURES_H
#define VENGINE_EVAL_HCE_PIECEFEATURES_H

#include "eval/hce/EvalContext.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include "eval/hce/MobilityFeatures.hpp"
#include <algorithm>

namespace VEngine {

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
                ctx.pawnAttacks[1 - color], ctx.occ, color);

        for (int c = White; c <= Black; c++) {
            int them = 1 - c;
            uint64_t enemyOcc = ctx.board.getOccupancy()[them];
            uint64_t kingInner = ctx.kingInner[them];
            uint64_t kingOuter = ctx.kingOuter[them];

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
    inline void evaluateThreatMaps(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;
            uint64_t minorAttacks = ctx.attacks[them][Knight] | ctx.attacks[them][Bishop];
            uint64_t majors = ctx.pieces[c][Rook] | ctx.pieces[c][Queen];
            if (uint64_t b = minorAttacks & majors) {
                int cnt = Bitboard::countBits(b);
                sink(minor_threatens_major, c, -(cnt));
            }
            uint64_t hanging = ctx.allAttacks[them] & ~ctx.allAttacks[c];
            for (int p = Pawn; p <= Queen; p++) {
                if (uint64_t b = hanging & ctx.pieces[c][p]) {
                    int cnt = Bitboard::countBits(b);
                    sink(hanging_piece_penalty[p], c, -(cnt));
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateAdvancedThreats(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;

            uint64_t myPawns = ctx.pieces[c][Pawn];
            uint64_t sliders = ctx.pieces[c][Rook] | ctx.pieces[c][Queen];
            while (sliders) {
                int sq = Bitboard::getLsb(sliders);
                sliders &= sliders - 1;
                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);

                uint64_t forwardMask = (c == White) ? (sq / 8 == 7 ? 0ULL : ~((1ULL << (8 * (sq / 8 + 1))) - 1)) : (1ULL << (8 * (sq / 8))) - 1;
                uint64_t pawnsAhead = myPawns & fileMask & forwardMask;

                if (pawnsAhead) {
                    int pawnSq = (c == White) ? Bitboard::getLsb(pawnsAhead) : 63 - __builtin_clzll(pawnsAhead);
                    uint64_t enemyPawns = ctx.pieces[them][Pawn];
                    uint64_t adjFiles = ((fileMask << 1) & ~0x0101010101010101ULL) | ((fileMask >> 1) & ~0x8080808080808080ULL);
                    uint64_t forwardPawnMask = (c == White) ? ~((1ULL << (8 * (pawnSq / 8 + 1))) - 1) : (1ULL << (8 * (pawnSq / 8))) - 1;
                    if ((enemyPawns & (fileMask | adjFiles) & forwardPawnMask) == 0) {
                        sink(slider_behind_pawn, c, 1);
                    }
                }
            }

            uint64_t pushedPawns = (c == White) ? (myPawns << 8) : (myPawns >> 8);
            pushedPawns &= ~ctx.occ;
            uint64_t safePushes = pushedPawns & ~ctx.allAttacks[them];

            if (safePushes) {
                uint64_t pushAttacks = VEngine::Bitboard::getPawnAttacksBB(safePushes, c);

                uint64_t enemyMinors = ctx.pieces[them][Knight] | ctx.pieces[them][Bishop];
                if (pushAttacks & enemyMinors) {
                    int threatCount = Bitboard::countBits(pushAttacks & enemyMinors);
                    sink(safe_pawn_push_threat, c, threatCount);
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateKingSafety(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;
            uint64_t kingZone = ctx.kingInner[c] | ctx.kingOuter[c];
            const uint64_t vulnerableRing = ctx.kingInner[c] & ~ctx.pawnAttacks[c];
            uint64_t pressure = 0;
            int attackUnits = 0;
            int attackers = 0;
            for (int p = Knight; p <= Queen; p++) {
                uint64_t bb = ctx.pieces[them][p];
                while (bb) {
                    int sq = Bitboard::getLsb(bb);
                    Bitboard::popLsb(bb);
                    uint64_t pieceAttacks = getPieceAttacks(p, sq, ctx.occ, them);
                    if (pieceAttacks & kingZone) {
                        attackers++;
                        attackUnits += attack_weights[p];
                        pressure |= pieceAttacks & vulnerableRing;
                    }
                }
            }
            if (attackers >= 2) {
                attackUnits += std::min(3, Bitboard::countBits(pressure));
                const int32_t& penalty = safety_table[std::min(99, attackUnits)];
                sink(penalty, c, 1);
            }
        }
    }

        template<class Sink>
    inline void evaluatePawnStorm(EvalContext& ctx, Sink& sink) {
        uint64_t stormMask[2] = {
            (ctx.kingSq[White] % 8 < 4) ? 0xF0F0F0F0F0F0F0F0ULL : 0x0F0F0F0F0F0F0F0FULL,
            (ctx.kingSq[Black] % 8 < 4) ? 0xF0F0F0F0F0F0F0F0ULL : 0x0F0F0F0F0F0F0F0FULL
        };

        for (int c = White; c <= Black; c++) {
            uint64_t bb = ctx.pieces[c][Pawn];
            while (bb) {
                int sq = Bitboard::getLsb(bb);
                Bitboard::popLsb(bb);
                if ((1ULL << sq) & stormMask[c]) {
                    int tableSq = (c == White) ? (sq ^ 56) : sq;
                    const int32_t& raw_storm = pawn_storm[tableSq];
                    sink(raw_storm, c, 1);
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateKingShelter(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int ksq = ctx.kingSq[c];
            int kFile = ksq % 8;

            if (kFile >= 3 && kFile <= 4) continue;

            uint64_t myPawns = ctx.pieces[c][Pawn];

            for (int f = std::max(0, kFile - 1); f <= std::min(7, kFile + 1); f++) {
                uint64_t fileMask = 0x0101010101010101ULL << f;
                uint64_t pawnsOnFile = myPawns & fileMask;

                int rankIdx = 0;
                if (pawnsOnFile) {
                    int psq = (c == White) ? Bitboard::getLsb(pawnsOnFile) : 63 - __builtin_clzll(pawnsOnFile);
                    int rank = psq / 8;
                    rankIdx = (c == White) ? rank : 7 - rank;
                }

                sink(shelter_penalty[rankIdx], c, -(1));
            }
        }
    }

    template<class Sink>
    inline void evaluateOutposts(EvalContext& ctx, Sink& sink) {
        const uint64_t OUTPOST_RANKS[2] = {
            0x0000FFFFFF000000ULL,
            0x000000FFFFFF0000ULL
        };

        for (int c = White; c <= Black; c++) {
            int them = 1 - c;

            uint64_t knightOutposts = ctx.pieces[c][Knight] & OUTPOST_RANKS[c] & ctx.pawnAttacks[c];
            while (knightOutposts) {
                int sq = Bitboard::getLsb(knightOutposts);
                Bitboard::popLsb(knightOutposts);

                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
                uint64_t adjFiles = ((fileMask << 1) & ~0x0101010101010101ULL) | ((fileMask >> 1) & ~0x8080808080808080ULL);
                uint64_t forwardMask = (c == White) ? (sq / 8 == 7 ? 0ULL : ~((1ULL << (8 * (sq / 8 + 1))) - 1)) : (1ULL << (8 * (sq / 8))) - 1;

                if ((ctx.pieces[them][Pawn] & adjFiles & forwardMask) == 0) {

                    sink(knight_outpost, c, 2);
                } else {

                    sink(knight_outpost, c, 1);
                }
            }

            uint64_t bishopOutposts = ctx.pieces[c][Bishop] & OUTPOST_RANKS[c] & ctx.pawnAttacks[c];
            if (bishopOutposts) {
                int cnt = Bitboard::countBits(bishopOutposts);
                sink(bishop_outpost, c, cnt);
            }
        }
    }

    template<class Sink>
    inline void evaluatePositionalFeatures(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {
            int them = 1 - c;

            if (Bitboard::countBits(ctx.pieces[c][Bishop]) >= 2) {
                sink(bishop_pair, c, 1);
            }

            int rooksSemiOpen = 0;
            uint64_t bb = ctx.pieces[c][Rook];
            while (bb) {
                int sq = Bitboard::getLsb(bb);
                Bitboard::popLsb(bb);
                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
                bool noFriendlyPawn = (ctx.pieces[c][Pawn] & fileMask) == 0;
                bool noEnemyPawn = (ctx.pieces[them][Pawn] & fileMask) == 0;

                if (noFriendlyPawn && noEnemyPawn) {

                    sink(rook_open_file, c, 1);
                } else if (noFriendlyPawn) {
                    rooksSemiOpen++;
                }
            }

            if (rooksSemiOpen == 1) {
                sink(rook_semi_open[0], c, 1);
            } else if (rooksSemiOpen >= 2) {
                sink(rook_semi_open[1], c, 1);
            }

            uint64_t pawns = ctx.pieces[c][Pawn];
            uint64_t enemyPawns = ctx.pieces[them][Pawn];
            while (pawns) {
                int sq = Bitboard::getLsb(pawns);
                Bitboard::popLsb(pawns);

                uint64_t fileMask = 0x0101010101010101ULL << (sq % 8);
                uint64_t adjMask = ((fileMask << 1) & ~0x0101010101010101ULL) | ((fileMask >> 1) & ~0x8080808080808080ULL);
                uint64_t forwardMask = (c == White) ? (sq / 8 == 7 ? 0ULL : ~((1ULL << (8 * (sq / 8 + 1))) - 1)) : (1ULL << (8 * (sq / 8))) - 1;

                bool isPassed = (enemyPawns & (fileMask | adjMask) & forwardMask) == 0;
                if (isPassed) {

                    int frontSq = (c == White) ? sq + 8 : sq - 8;
                    if (frontSq >= 0 && frontSq < 64 && (ctx.occ & (1ULL << frontSq))) {
                        sink(blocked_passed_pawn_penalty, c, 1);
                    }
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateTrappedPieces(EvalContext& ctx, Sink& sink) {
        for (int c = White; c <= Black; c++) {

            uint64_t bishops = ctx.pieces[c][Bishop];
            while (bishops) {
                int sq = Bitboard::getLsb(bishops);
                Bitboard::popLsb(bishops);
                if (c == White) {
                    if (sq == SqA7 && (ctx.pieces[Black][Pawn] & (1ULL << SqB6))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    } else if (sq == SqH7 && (ctx.pieces[Black][Pawn] & (1ULL << SqG6))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    }
                } else {
                    if (sq == SqA2 && (ctx.pieces[White][Pawn] & (1ULL << SqB3))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    } else if (sq == SqH2 && (ctx.pieces[White][Pawn] & (1ULL << SqG3))) {
                        sink(trapped_bishop_penalty, c, -(1));
                    }
                }
            }

            uint64_t knights = ctx.pieces[c][Knight];
            while (knights) {
                int sq = Bitboard::getLsb(knights);
                Bitboard::popLsb(knights);
                if (c == White) {
                    if (sq == SqA8 && ((ctx.pieces[Black][Pawn] & (1ULL << SqA7)) || (ctx.pieces[Black][Pawn] & (1ULL << SqB7)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    } else if (sq == SqH8 && ((ctx.pieces[Black][Pawn] & (1ULL << SqH7)) || (ctx.pieces[Black][Pawn] & (1ULL << SqG7)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    }
                } else {
                    if (sq == SqA1 && ((ctx.pieces[White][Pawn] & (1ULL << SqA2)) || (ctx.pieces[White][Pawn] & (1ULL << SqB2)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    } else if (sq == SqH1 && ((ctx.pieces[White][Pawn] & (1ULL << SqH2)) || (ctx.pieces[White][Pawn] & (1ULL << SqG2)))) {
                        sink(trapped_knight_penalty, c, -(1));
                    }
                }
            }

            uint64_t rooks = ctx.pieces[c][Rook];
            while (rooks) {
                int sq = Bitboard::getLsb(rooks);
                Bitboard::popLsb(rooks);
                if (c == White) {
                    if ((sq == SqH1 || sq == SqG1) && (ctx.kingSq[White] == SqF1 || ctx.kingSq[White] == SqG1)) {
                        sink(trapped_rook_penalty, c, -(1));
                    } else if ((sq == SqA1 || sq == SqB1) && (ctx.kingSq[White] == SqC1 || ctx.kingSq[White] == SqB1)) {
                        sink(trapped_rook_penalty, c, -(1));
                    }
                } else {
                    if ((sq == SqH8 || sq == SqG8) && (ctx.kingSq[Black] == SqF8 || ctx.kingSq[Black] == SqG8)) {
                        sink(trapped_rook_penalty, c, -(1));
                    } else if ((sq == SqA8 || sq == SqB8) && (ctx.kingSq[Black] == SqC8 || ctx.kingSq[Black] == SqB8)) {
                        sink(trapped_rook_penalty, c, -(1));
                    }
                }
            }
        }
    }

    template<class Sink>
    inline void evaluateSpace(EvalContext& ctx, Sink& sink) {
        if (ctx.board.getEvalState().phase < SPACE_MIN_PHASE) return;

        for (int c = White; c <= Black; c++) {
            int minorCount = Bitboard::countBits(ctx.pieces[c][Knight] | ctx.pieces[c][Bishop]);

            uint64_t safeSpace = 0;
            if (c == White) {
                safeSpace = 0x00003C3C3C000000ULL & ~ctx.pawnAttacks[Black] & ~ctx.pieces[White][Pawn];
            } else {
                safeSpace = 0x0000003C3C3C0000ULL & ~ctx.pawnAttacks[White] & ~ctx.pieces[Black][Pawn];
            }
            int spaceCount = Bitboard::countBits(safeSpace);

            sink(space_weight, c, spaceCount * minorCount);
        }
    }

    template<class Sink>
    inline void evaluateImbalance(EvalContext& ctx, Sink& sink) {
        int wPawns = Bitboard::countBits(ctx.pieces[White][Pawn]);
        int bPawns = Bitboard::countBits(ctx.pieces[Black][Pawn]);
        int totalPawns = wPawns + bPawns;

        int pawnDelta = totalPawns - 8;

        for (int c = White; c <= Black; c++) {
            int knights = Bitboard::countBits(ctx.pieces[c][Knight]);
            int bishops = Bitboard::countBits(ctx.pieces[c][Bishop]);
            int rooks = Bitboard::countBits(ctx.pieces[c][Rook]);

            sink(knight_pawn_scaling, c, pawnDelta * knights);
            sink(bishop_pawn_scaling, c, -pawnDelta * bishops);
            sink(rook_pawn_scaling, c, -pawnDelta * rooks);
        }
    }

    template<class Sink>
    inline void visitPieceFeatures(EvalContext& ctx, Sink& sink) {
        generateAttacksAndMobility(ctx, sink);
        evaluatePawnStorm(ctx, sink);
        evaluateKingShelter(ctx, sink);
        evaluateOutposts(ctx, sink);
        evaluatePositionalFeatures(ctx, sink);
        evaluateTrappedPieces(ctx, sink);
        evaluateSpace(ctx, sink);
        evaluateImbalance(ctx, sink);
        evaluateThreatMaps(ctx, sink);
        evaluateAdvancedThreats(ctx, sink);
        evaluateKingSafety(ctx, sink);
    }

}

#endif // VENGINE_EVAL_HCE_PIECEFEATURES_H
