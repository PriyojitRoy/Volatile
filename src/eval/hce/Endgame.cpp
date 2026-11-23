#include "eval/hce/Evaluate.hpp"
#include "core/Bitboard.hpp"
#include "eval/hce/Endgame.hpp"
#include "eval/hce/EvaluateConstants.hpp"
#include <algorithm>

namespace VEngine {
    
    int Endgame::scaleFactor(const Board& board, int phase) {
        
        if (board.isInsufficientMaterial()) return 0;
        if (phase >= 12) return 128;
        if (!(board.getPieces(Pawn, Both) | board.getPieces(Rook, Both) | board.getPieces(Queen, Both))) {
            int whiteKnights = Bitboard::countBits(board.getPieces(Knight, White));
            int blackKnights = Bitboard::countBits(board.getPieces(Knight, Black));
            int whiteMinors = Bitboard::countBits(board.getPieces(Knight, White) | board.getPieces(Bishop, White));
            int blackMinors = Bitboard::countBits(board.getPieces(Knight, Black) | board.getPieces(Bishop, Black));
            if ((whiteKnights == 2 && whiteMinors == 2 && blackMinors == 0) ||
                (blackKnights == 2 && blackMinors == 2 && whiteMinors == 0)) return 16;
            if (whiteMinors == 1 && blackMinors == 1) return 32;
        }
        if (!(board.getPieces(Knight, Both) | board.getPieces(Rook, Both) | board.getPieces(Queen, Both)) &&
            Bitboard::countBits(board.getPieces(Bishop, White)) == 1 &&
            Bitboard::countBits(board.getPieces(Bishop, Black)) == 1) {
            int white = Bitboard::getLsb(board.getPieces(Bishop, White));
            int black = Bitboard::getLsb(board.getPieces(Bishop, Black));
            if (((white / 8 + white % 8) & 1) != ((black / 8 + black % 8) & 1)) return 40;
        }
        return 128;
    }

    int32_t Endgame::fixedBonus(const EvalContext& ctx, int phase) {
        return evaluateAdvancedEndgameFundamentals(ctx) + (phase < 12 ? evaluateRuleOfSquare(ctx) : 0);
    }

    int32_t Endgame::applyEndgameScaling(const EvalContext& ctx, int32_t eg_score, int phase) {
        if (phase < 12) eg_score += evaluateRuleOfSquare(ctx);
        return eg_score * scaleFactor(ctx.board, phase) / 128;
    }

    int32_t Endgame::evaluateRuleOfSquare(const EvalContext& ctx) {
        
        int score = 0;
        for (int c = White; c <= Black; ++c) {
            int them = 1 - c;
            // The geometric rule only establishes a race against a lone king.
            if (ctx.board.getOccupancy()[them] != ctx.pieces[them][King]) continue;
            uint64_t pawns = ctx.pieces[c][Pawn];
            while (pawns) {
                int sq = Bitboard::getLsb(pawns);
                Bitboard::popLsb(pawns);
                int rank = sq / 8;
                int distance = c == White ? 7 - rank : rank;
                if (distance < 1 || distance > 3) continue;
                int step = c == White ? 8 : -8;
                uint64_t path = 0;
                for (int next = sq + step; next >= 0 && next < 64; next += step)
                    path |= 1ULL << next;
                if (path & ctx.occ) continue;
                int king = ctx.kingSq[them];
                int promotionRank = c == White ? 7 : 0;
                int kingDistance = std::max(std::abs(king % 8 - sq % 8),
                                            std::abs(king / 8 - promotionRank));
                int kingMoves = distance - (ctx.board.getSideToMove() == c ? 1 : 0);
                if (kingDistance > kingMoves) score += c == White ? 500 : -500;
            }
        }
        return score;
    }

    int32_t Endgame::evaluateAdvancedEndgameFundamentals(const EvalContext& ctx) {
        
        int32_t score = 0;
        
        // Tarrasch Rule (Rook behind passed pawns)
        uint64_t wRooks = ctx.pieces[White][Rook];
        while (wRooks) {
            int sq = Bitboard::getLsb(wRooks);
            wRooks &= wRooks - 1;
            uint64_t forwardFile = sq / 8 == 7 ? 0ULL :
                ~((1ULL << (8 * (sq / 8 + 1))) - 1) & (0x0101010101010101ULL << (sq % 8));
            // If there's a friendly or enemy passed pawn on this forward file, rook is behind it!
            if (forwardFile & (ctx.pieces[White][Pawn] | ctx.pieces[Black][Pawn])) {
                score += unpack_eg(endgame_tarrasch_bonus);
            }
        }
        uint64_t bRooks = ctx.pieces[Black][Rook];
        while (bRooks) {
            int sq = Bitboard::getLsb(bRooks);
            bRooks &= bRooks - 1;
            uint64_t forwardFile = ((1ULL << (8 * (sq / 8))) - 1) & (0x0101010101010101ULL << (sq % 8));
            if (forwardFile & (ctx.pieces[White][Pawn] | ctx.pieces[Black][Pawn])) {
                score -= unpack_eg(endgame_tarrasch_bonus);
            }
        }

        // Bad Bishop Penalty
        uint64_t wBishops = ctx.pieces[White][Bishop];
        uint64_t wPawns = ctx.pieces[White][Pawn];
        int wLightPawns = Bitboard::countBits(wPawns & 0x55AA55AA55AA55AAULL);
        int wDarkPawns = Bitboard::countBits(wPawns & 0xAA55AA55AA55AA55ULL);
        while (wBishops) {
            int sq = Bitboard::getLsb(wBishops);
            wBishops &= wBishops - 1;
            bool isLight = ((sq / 8) + (sq % 8)) % 2 != 0;
            if (isLight && wLightPawns >= 4) score -= unpack_eg(endgame_bad_bishop_penalty);
            if (!isLight && wDarkPawns >= 4) score -= unpack_eg(endgame_bad_bishop_penalty);
        }
        uint64_t bBishops = ctx.pieces[Black][Bishop];
        uint64_t bPawns = ctx.pieces[Black][Pawn];
        int bLightPawns = Bitboard::countBits(bPawns & 0x55AA55AA55AA55AAULL);
        int bDarkPawns = Bitboard::countBits(bPawns & 0xAA55AA55AA55AA55ULL);
        while (bBishops) {
            int sq = Bitboard::getLsb(bBishops);
            bBishops &= bBishops - 1;
            bool isLight = ((sq / 8) + (sq % 8)) % 2 != 0;
            if (isLight && bLightPawns >= 4) score += unpack_eg(endgame_bad_bishop_penalty);
            if (!isLight && bDarkPawns >= 4) score += unpack_eg(endgame_bad_bishop_penalty);
        }

        // Flank Pawn Majorities
        uint64_t kingsideMask = 0xE0E0E0E0E0E0E0E0ULL; // f, g, h files
        uint64_t queensideMask = 0x0707070707070707ULL; // a, b, c files
        
        int wKingPawns = Bitboard::countBits(wPawns & kingsideMask);
        int bKingPawns = Bitboard::countBits(bPawns & kingsideMask);
        if (wKingPawns > bKingPawns && bKingPawns <= 1) score += unpack_eg(endgame_flank_majority_bonus);
        if (bKingPawns > wKingPawns && wKingPawns <= 1) score -= unpack_eg(endgame_flank_majority_bonus);

        int wQueenPawns = Bitboard::countBits(wPawns & queensideMask);
        int bQueenPawns = Bitboard::countBits(bPawns & queensideMask);
        if (wQueenPawns > bQueenPawns && bQueenPawns <= 1) score += unpack_eg(endgame_flank_majority_bonus);
        if (bQueenPawns > wQueenPawns && wQueenPawns <= 1) score -= unpack_eg(endgame_flank_majority_bonus);

        // King Penetration
        int wKingSq = ctx.kingSq[White];
        if (wKingSq / 8 >= 4) score += unpack_eg(endgame_king_penetration_bonus); // Rank 5 or higher
        
        int bKingSq = ctx.kingSq[Black];
        if (bKingSq / 8 <= 3) score -= unpack_eg(endgame_king_penetration_bonus); // Rank 4 or lower (from White's perspective)

        return score;
    }

    }
