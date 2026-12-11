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

#include <iostream>
#include <string>
#include <cstdlib>
#include <filesystem>
#include <vector>
#include <sstream>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sys/wait.h>

namespace fs = std::filesystem;

// ========================================================================
// SPRT Configuration
// Edit these values to change the test parameters.
// ========================================================================
struct SPRTConfig {
    // Engine Paths
    std::string testEnginePath;
    std::string baseEnginePath;

    // Testing Framework Selection
    bool useFastChess = true;
    std::string runnerPath;

    // Opening Book (Using the local UHO dataset)
    std::string openingBook;
    std::string syzygyPath;

    // Match Parameters
    std::string longTimeControl  = "20+1";
    std::string shortTimeControl = "10+0.1";
    fs::path resultsDirectory;
    int concurrency = 10;
    int games       = 5000;

    // SPRT Bounds (Testing for a strict Elo improvement)
    double elo0  = 0.0;
    double elo1  = 5.0;
    double alpha = 0.05;
    double beta  = 0.05;

    SPRTConfig() {
        fs::path selfPath     = fs::canonical("/proc/self/exe");
        fs::path selfDir      = selfPath.parent_path();    // <projectRoot>/build_tests
        fs::path projectRoot  = selfDir.parent_path();     // <projectRoot>/
        fs::path masterFolder = projectRoot.parent_path(); // Parent of Volatile

        if (useFastChess) {
            runnerPath = (masterFolder / "fastchess" / "fastchess").string();
        } else {
            runnerPath = (masterFolder / "cutechess" / "build" / "cutechess-cli").string();
        }

        testEnginePath   = (projectRoot / "build" / "Volatile").string();
        baseEnginePath   = (projectRoot / "build_base" / "Volatile").string();
        openingBook      = (projectRoot / "uho" / "Lichess" / "UHO_Lichess_4852_v1.epd.part_aa").string();
        syzygyPath       = (projectRoot / "syzgy345").string();
        resultsDirectory = selfDir / "sprt_results";
    }
};

// ========================================================================
// Utility Functions
// ========================================================================
bool fileExists(const std::string& path) {
    return fs::exists(path);
}

std::string shellQuote(const std::string& value) {
    std::string quoted = "'";
    for (char c : value)
        quoted += c == '\'' ? "'\\''" : std::string(1, c);
    return quoted + "'";
}

bool checkRunner(const std::string& command) {
    std::string checkCmd = shellQuote(command) + " --version > /dev/null 2>&1";
    // If running in Windows, suppressing output is slightly different,
    // but std::system with > /dev/null often works if running under bash/msys,
    // or we just trust the user on Windows.
#ifdef _WIN32
    checkCmd = command + " --version > nul 2>&1";
#endif
    return std::system(checkCmd.c_str()) == 0;
}

std::string matchCommand(const SPRTConfig& config, const std::string& timeControl) {

    std::ostringstream cmd;

    cmd << shellQuote(config.runnerPath) << " -engine " << shellQuote("cmd=" + config.testEnginePath) << " name=Test"
        << " -engine " << shellQuote("cmd=" + config.baseEnginePath) << " name=Base"
        << " -each " << (config.useFastChess ? "" : "proto=uci ") << shellQuote("tc=" + timeControl)
        << " option.Hash=16" << ' ' << shellQuote("option.SyzygyPath=" + config.syzygyPath) << " -rounds "
        << config.games << " -games 2 -repeat"
        << " -concurrency " << config.concurrency << " -tb " << shellQuote(config.syzygyPath) << " -openings "
        << shellQuote("file=" + config.openingBook) << " format=epd order=random"
        << (config.useFastChess ? " plies=16" : "") << " -sprt alpha=" << config.alpha << " beta=" << config.beta
        << " elo0=" << config.elo0 << " elo1=" << config.elo1 << " -recover -ratinginterval 10";

    return cmd.str();
}

bool runMatch(const SPRTConfig& config, const std::string& label, const std::string& timeControl,
              const fs::path& logPath) {
    std::ofstream log(logPath);
    if (!log) {
        std::cerr << "[ERROR] Cannot create result file: " << logPath << std::endl;
        return false;
    }
    const std::string command = matchCommand(config, timeControl);
    auto print                = [&](const std::string& text) {
        std::cout << text << std::flush;
        log << text << std::flush;
    };
    print("\n===================================================\n"
          "[INFO] " +
          label +
          " SPRT: Test vs Base\n"
          "[INFO] Time control: " +
          timeControl +
          "\n"
          "[INFO] Syzygy tablebases: " +
          config.syzygyPath +
          "\n"
          "[INFO] Results: " +
          logPath.string() +
          "\n"
          "[INFO] Command: " +
          command +
          "\n"
          "===================================================\n");

    const auto start = std::chrono::steady_clock::now();
    FILE* pipe       = popen((command + " 2>&1").c_str(), "r");
    if (!pipe) {
        print("[ERROR] Unable to launch match runner.\n");
        return false;
    }

    // Tee both runner streams to the terminal and this match's evidence file.
    char buffer[4096];
    while (fgets(buffer, sizeof(buffer), pipe))
        print(buffer);
    const bool readFailed = ferror(pipe) != 0;
    const int status      = pclose(pipe);
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    const int exitCode = status != -1 && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    std::ostringstream footer;
    footer << "\n[INFO] " << label << " elapsed time: " << std::setfill('0') << std::setw(2) << elapsed / 3600000 << ':'
           << std::setw(2) << (elapsed / 60000) % 60 << ':' << std::setw(2) << (elapsed / 1000) % 60 << '.'
           << std::setw(3) << elapsed % 1000 << " (HH:MM:SS.mmm)\n"
           << "[INFO] Runner exit code: " << exitCode << '\n';
    if (exitCode != 0 || readFailed)
        footer << "[ERROR] Match execution failed; this log is incomplete.\n";
    footer << "[INFO] SPRT acceptance/rejection is reported by the runner above; "
              "a zero exit code alone does not establish an Elo gain.\n";
    print(footer.str());
    if (!log)
        std::cerr << "[ERROR] Could not save complete output to " << logPath << std::endl;
    return exitCode == 0 && !readFailed && log.good();
}

// ========================================================================
// Main Execution
// ========================================================================
int main(int argc, char* argv[]) {
    SPRTConfig config;

    std::cout << "===================================================" << std::endl;
    std::cout << " VEngine SPRT Testing Framework" << std::endl;
    std::cout << "===================================================" << std::endl;

    // Validate the test runner installation
    if (!checkRunner(config.runnerPath)) {
        std::cerr << "[ERROR] '" << config.runnerPath << "' could not be found or executed." << std::endl;
        std::cerr << "        Please install fastchess or cutechess-cli system-wide," << std::endl;
        std::cerr << "        OR update the 'runnerPath' variable in tests/RunSPRT.cpp." << std::endl;
        return 1;
    }

    // Validate Engine Binaries
    if (!fileExists(config.testEnginePath)) {
        std::cerr << "[ERROR] Test engine not found at: " << fs::absolute(config.testEnginePath) << std::endl;
        std::cerr << "        Make sure you compile your new changes into the 'build' folder." << std::endl;
        return 1;
    }
    if (!fileExists(config.baseEnginePath)) {
        std::cerr << "[ERROR] Base engine not found at: " << fs::absolute(config.baseEnginePath) << std::endl;
        std::cerr << "        Make sure you compile the baseline into '"
                  << fs::path(config.baseEnginePath).parent_path() << "'." << std::endl;
        return 1;
    }

    // Validate Opening Book
    if (!fileExists(config.openingBook)) {
        // Try to reconstruct from parts if they exist
        std::string partsCheck = "ls " + config.openingBook + ".part_* > /dev/null 2>&1";
        if (std::system(partsCheck.c_str()) == 0) {
            std::cout << "[INFO] Reconstructing opening book from parts..." << std::endl;
            std::string concatCmd = "cat " + config.openingBook + ".part_* > " + config.openingBook;
            std::system(concatCmd.c_str());
        }
    }

    if (!fileExists(config.openingBook)) {
        std::cerr << "[ERROR] Opening book not found at: " << fs::absolute(config.openingBook) << std::endl;
        return 1;
    }

    std::error_code syzygyError;
    if (!fs::is_directory(config.syzygyPath, syzygyError)) {
        std::cerr << "[ERROR] Syzygy tablebase directory is missing or inaccessible: " << config.syzygyPath
                  << std::endl;
        return 1;
    }

    // Each invocation gets its own directory, preserving earlier evidence.
    fs::path sessionDirectory;
    try {
        fs::create_directories(config.resultsDirectory);
        const auto now = std::time(nullptr);
        std::ostringstream stamp;
        stamp << std::put_time(std::localtime(&now), "%Y%m%d-%H%M%S");
        for (unsigned suffix = 0;; ++suffix) {
            sessionDirectory = config.resultsDirectory / (stamp.str() + "-" + std::to_string(suffix));
            if (fs::create_directory(sessionDirectory))
                break;
        }
    } catch (const fs::filesystem_error& error) {
        std::cerr << "[ERROR] Cannot create results directory: " << error.what() << std::endl;
        return 1;
    }

    std::cout << "[INFO] Running long-time SPRT, then short-time SPRT independently." << std::endl;
    const bool shortOK = runMatch(config, "Short-time", config.shortTimeControl, sessionDirectory / "short_time.txt");
    const bool longOK  = runMatch(config, "Long-time", config.longTimeControl, sessionDirectory / "long_time.txt");
    std::cout << "[INFO] Both match logs: " << sessionDirectory << std::endl;
    return longOK && shortOK ? 0 : 1;
}
