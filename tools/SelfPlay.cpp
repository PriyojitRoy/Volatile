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

#include "tools/SelfPlay.hpp"

#include "common.h"
#include "core/Board.hpp"
#include "core/Constants.hpp"
#include "core/GameHistory.hpp"
#include "core/Move.hpp"
#include "core/MoveGen.hpp"
#include "search/Search.hpp"
#include "search/SearchConstants.hpp"
#include "search/TT.hpp"

namespace VEngine::SelfPlay {

    namespace {
        constexpr const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
        constexpr int NO_TIME_LIMIT = std::numeric_limits<int>::max() / 2;
        constexpr int TT_MB = 16;
        constexpr int MAX_GAME_PLIES = 400;
        // Adjudication, in Volatile's eval units (about 3.7 per Stockfish centipawn).
        constexpr int WIN_SCORE = 1500;       // won after WIN_PLIES plies in a row beyond this
        constexpr int WIN_PLIES = 4;
        constexpr int DRAW_SCORE = 20;        // drawn after DRAW_PLIES plies in a row within this,
        constexpr int DRAW_PLIES = 12;        // counted from ply DRAW_START_PLY on
        constexpr int DRAW_START_PLY = 80;
        constexpr int RECORD_LIMIT = 1200;    // positions scored beyond this are not kept

        struct Game {
            std::vector<std::string> quiet;   // FENs of the quiet positions seen
            const char* result = "0.5";
            bool valid = false;               // false: opening discarded
        };

        std::vector<Move> legalMoves(Board& board) {
            MoveList list;
            MoveGen::generateAllMoves(board, list);
            const int stm = board.getSideToMove();
            const uint64_t pinned = board.getKingBlockers()[stm] & board.getOccupancy()[stm];
            const uint64_t checkers = board.getCheckersBB();
            std::vector<Move> legal;
            for (int i = 0; i < list.size(); i++)
                if (board.isLegalFast(list[i], pinned, checkers)) legal.push_back(list[i]);
            return legal;
        }

        // The FEN part of a book line: its first four fields, plus the move counters if present.
        std::string bookFen(const std::string& line) {
            std::istringstream in(line);
            std::vector<std::string> fields;
            std::string field;
            while (fields.size() < 6 && in >> field) fields.push_back(field);
            if (fields.size() < 4) return "";
            std::string fen = fields[0] + ' ' + fields[1] + ' ' + fields[2] + ' ' + fields[3];
            const auto numeric = [](const std::string& s) {
                return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return std::isdigit(c); });
            };
            if (fields.size() == 6 && numeric(fields[4]) && numeric(fields[5]))
                return fen + ' ' + fields[4] + ' ' + fields[5];
            return fen + " 0 1";
        }

        Game play(const Options& o, const std::vector<std::string>& book, std::mt19937_64& rng,
                  TranspositionTable& tt) {
            Game game;
            Board board;
            GameHistory history;
            board.parseFen(book.empty() ? START_FEN : book[rng() % book.size()]);
            for (int i = 0; i < o.randomPlies; i++) {
                const auto moves = legalMoves(board);
                if (moves.empty()) return game;
                history.makeMove(board, moves[rng() % moves.size()]);
            }

            tt.clear();
            auto search = std::make_unique<Search>(tt);
            std::uniform_int_distribution<int> budget(std::max(1, o.nodes * 9 / 10), std::max(1, o.nodes * 11 / 10));
            int winStreak = 0;   // plies in a row beyond WIN_SCORE: positive for White, negative for Black
            int drawStreak = 0;

            for (int ply = 0;; ply++) {
                const auto moves = legalMoves(board);
                const bool inCheck = board.isCheck();
                if (moves.empty()) {
                    game.result = !inCheck ? "0.5" : board.getSideToMove() == White ? "0.0" : "1.0";
                    break;
                }
                if (board.getHalfMoveClock() >= 100 || board.isThreefoldRepetition()
                    || board.isInsufficientMaterial() || ply >= MAX_GAME_PLIES)
                    break;

                search->maxNodesLimit = budget(rng);
                const Move best = search->getBestMove(board, NO_TIME_LIMIT, NO_TIME_LIMIT, MAX_PLY);
                if (best.getData() == 0) return game;

                // With a single legal move the search returns at once and leaves no score.
                if (moves.size() > 1) {
                    const int score = search->lastEvalScore;
                    const int white = board.getSideToMove() == White ? score : -score;
                    if (ply == 0 && std::abs(score) > o.maxOpeningScore) return game;
                    if (!inCheck && !best.isCapture() && !best.isPromotion() && std::abs(score) < RECORD_LIMIT)
                        game.quiet.push_back(board.toFen());

                    winStreak = white >= WIN_SCORE    ? std::max(winStreak, 0) + 1
                              : white <= -WIN_SCORE ? std::min(winStreak, 0) - 1
                                                    : 0;
                    drawStreak = ply >= DRAW_START_PLY && std::abs(score) <= DRAW_SCORE ? drawStreak + 1 : 0;
                    if (winStreak >= WIN_PLIES) { game.result = "1.0"; break; }
                    if (winStreak <= -WIN_PLIES) { game.result = "0.0"; break; }
                    if (drawStreak >= DRAW_PLIES) break;
                }
                history.makeMove(board, best);
            }
            game.valid = true;
            return game;
        }
    }

    uint64_t run(const Options& o, std::ostream& log) {
        std::vector<std::string> book;
        if (!o.book.empty()) {
            std::ifstream in(o.book);
            if (!in) {
                log << "selfplay: cannot read " << o.book << std::endl;
                return 0;
            }
            for (std::string line; std::getline(in, line);)
                if (auto fen = bookFen(line); !fen.empty()) book.push_back(fen);
        }
        std::ofstream out(o.output, std::ios::app);
        if (!out) {
            log << "selfplay: cannot write " << o.output << std::endl;
            return 0;
        }

        const uint64_t seed = o.seed ? o.seed : (uint64_t(std::random_device{}()) << 32) ^ std::random_device{}();
        std::atomic<int> claimed{0};
        std::mutex mutex;
        int finished = 0, discarded = 0, wins = 0, draws = 0, losses = 0;
        uint64_t written = 0;
        const auto start = std::chrono::steady_clock::now();

        log << "selfplay: " << o.games << " games, " << o.threads << " threads, " << o.nodes
            << " nodes per move, " << (book.empty() ? std::string("start position") : o.book) << " + "
            << o.randomPlies << " random plies -> " << o.output << std::endl;

        auto worker = [&](int index) {
            std::mt19937_64 rng(seed + 0x9E3779B97F4A7C15ULL * (index + 1));
            TranspositionTable tt(TT_MB);
            while (claimed.fetch_add(1) < o.games) {
                Game game = play(o, book, rng, tt);
                std::shuffle(game.quiet.begin(), game.quiet.end(), rng);
                if (static_cast<int>(game.quiet.size()) > o.samplesPerGame) game.quiet.resize(o.samplesPerGame);

                std::lock_guard<std::mutex> lock(mutex);
                if (!game.valid) {
                    claimed.fetch_sub(1);   // play another game in its place
                    discarded++;
                    continue;
                }
                for (const auto& fen : game.quiet) out << fen << " [" << game.result << "]\n";
                out.flush();
                written += game.quiet.size();
                const std::string result = game.result;
                (result == "1.0" ? wins : result == "0.0" ? losses : draws)++;
                if (++finished % 100 == 0 || finished == o.games) {
                    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                    log << "selfplay: " << finished << "/" << o.games << " games (+" << wins << " =" << draws
                        << " -" << losses << ", " << discarded << " openings discarded), " << written
                        << " positions, " << static_cast<int>(finished / std::max(seconds, 1e-9) * 3600)
                        << " games/hour" << std::endl;
                }
            }
        };

        std::vector<std::thread> threads;
        for (int i = 0; i < std::max(1, o.threads); i++) threads.emplace_back(worker, i);
        for (auto& t : threads) t.join();
        return written;
    }

    bool parse(int argc, char* argv[], Options& o, std::ostream& err) {
        for (int i = 0; i < argc; i++) {
            const std::string arg = argv[i];
            const auto eq = arg.find('=');
            if (eq == std::string::npos) {
                err << "selfplay: expected key=value, got \"" << arg << "\"" << std::endl;
                return false;
            }
            const std::string key = arg.substr(0, eq), value = arg.substr(eq + 1);
            try {
                if (key == "output") o.output = value;
                else if (key == "book") o.book = value;
                else if (key == "games") o.games = std::stoi(value);
                else if (key == "threads") o.threads = std::stoi(value);
                else if (key == "nodes") o.nodes = std::stoi(value);
                else if (key == "random") o.randomPlies = std::stoi(value);
                else if (key == "maxopening") o.maxOpeningScore = std::stoi(value);
                else if (key == "samples") o.samplesPerGame = std::stoi(value);
                else if (key == "seed") o.seed = std::stoull(value);
                else {
                    err << "selfplay: unknown option \"" << key << "\"" << std::endl;
                    return false;
                }
            } catch (const std::exception&) {
                err << "selfplay: bad number in \"" << arg << "\"" << std::endl;
                return false;
            }
        }
        if (o.output.empty()) {
            err << "usage: Volatile selfplay output=FILE [games=1000] [threads=1] [nodes=5000] [book=FILE]\n"
                   "                         [random=8] [maxopening=400] [samples=10] [seed=0]" << std::endl;
            return false;
        }
        return true;
    }
}
