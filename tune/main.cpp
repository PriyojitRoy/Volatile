#include "tuner.h"
#include "RuntimeEval.hpp"
#include "eval/hce/Evaluate.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace fs = std::filesystem;

static int validate(const fs::path& path, double k) {
    if (!(k > 0) || !std::isfinite(k)) throw std::runtime_error("Expected a positive fitted K");
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open validation file");

    std::string line;
    size_t count = 0;
    double loss = 0;
    while (std::getline(input, line)) {
        const auto last = line.find_last_not_of(" \t\r");
        if (last == std::string::npos) continue;
        const auto label = line.find_last_of('[');
        if (label == std::string::npos || line[last] != ']')
            throw std::runtime_error("Expected a FEN followed by a bracketed White WDL label");
        const std::string token = line.substr(label + 1, last - label - 1);
        size_t consumed = 0;
        const double outcome = std::stod(token, &consumed);
        if (consumed != token.size() || !(outcome == 0 || outcome == 0.5 || outcome == 1))
            throw std::runtime_error("Invalid WDL label");

        const auto& board = Volatile::runtimeBoard(line.substr(0, label));
        if (board.getCheckersBB()) continue;
        const int sign = board.getSideToMove() == VEngine::White ? 1 : -1;
        const double score = sign * VEngine::Evaluate::evaluate(board);
        const double residual = outcome - 1.0 / (1.0 + std::exp(-k * score / 400.0));
        loss += residual * residual;
        ++count;
    }
    if (!count) throw std::runtime_error("Empty validation set");
    std::cout << "Validation positions " << count << ", mean squared error " << loss / count << '\n';
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string(argv[1]) == "--validate") {
        if (argc != 4) throw std::runtime_error("Usage: run_texel_tuner --validate heldout.epd fitted_K");
        return validate(argv[2], std::stod(argv[3]));
    }

    std::vector<fs::path> paths;
    if (argc > 1) {
        for (int i = 1; i < argc; ++i) paths.emplace_back(argv[i]);
    } else {
        for (const auto& entry : fs::directory_iterator(TUNE_DIR))
            if (entry.is_regular_file() && entry.path().extension() == ".epd")
                paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());
    if (paths.empty()) throw std::runtime_error("No training datasets found");

    std::vector<Tuner::DataSource> sources;
    for (const auto& path : paths) {
        Tuner::DataSource source{};
        source.path = path.string();
        sources.push_back(source);
    }
    Tuner::run(sources);
}
