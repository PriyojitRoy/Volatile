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

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {

    
    fs::path selfDir    = fs::canonical(argv[0]).parent_path(); // build_tuner/
    fs::path projectRoot = fs::weakly_canonical(VENGINE_SOURCE_DIR);
    fs::path masterFolder = projectRoot.parent_path();          // Parent of Volatile

    fs::path spsaEngine  = selfDir / "Volatile_SPSA";
    fs::path openingBook = projectRoot / "uho" / "Lichess" / "UHO_SPRT.epd";
    fs::path tunerScript = projectRoot / "scripts" / "spsa_tuner.py";

    // ========================================================================
    // Testing Framework Selection
    // ========================================================================
    bool useFastChess = true;
    
    std::string runnerType = useFastChess ? "fastchess" : "cutechess";
    std::string runnerPath;
    // Update the paths as needed
    if (useFastChess) {
        runnerPath = (masterFolder / "fastchess" / "fastchess").string();
    } else {
        runnerPath = (masterFolder / "cutechess" / "build" / "cutechess-cli").string();
    }

    std::cout << "===================================================" << std::endl;
    std::cout << " VEngine SPSA Tuning Framework"                      << std::endl;
    std::cout << "===================================================" << std::endl;
    std::cout << "[INFO] Project root  : " << projectRoot  << std::endl;
    std::cout << "[INFO] SPSA engine   : " << spsaEngine   << std::endl;
    std::cout << "[INFO] Opening book  : " << openingBook  << std::endl;
    std::cout << "[INFO] Tuner script  : " << tunerScript  << std::endl;

    if (!std::getenv("VIRTUAL_ENV")) {
        std::cerr << "[FATAL] Python virtual environment is not activated." << std::endl;
        std::cerr << "        Run: source venv/bin/activate" << std::endl;
        return 1;
    }

    if (!fs::exists(spsaEngine)) {
        std::cerr << "[ERROR] Volatile_SPSA not found at: " << spsaEngine << std::endl;
        std::cerr << "        Rebuild with: cmake -B build_tuner tune/ && make -C build_tuner -j$(nproc)" << std::endl;
        return 1;
    }

    if (!fs::exists(openingBook)) {
        std::cerr << "[ERROR] Opening book not found at: " << openingBook << std::endl;
        return 1;
    }

    std::string tuningMode = "--mode unified";
    std::string cmd = "python3 " + tunerScript.string()
                    + " " + runnerType
                    + " " + runnerPath
                    + " " + openingBook.string()
                    + " " + spsaEngine.string()
                    + " " + tuningMode;

    std::cout << "[INFO] Launching Python orchestrator..." << std::endl << std::endl;
    int result = std::system(cmd.c_str());

    if (result != 0) {
        std::cerr << "[ERROR] SPSA Tuner exited with code " << result << std::endl;
        return 1;
    }

    return 0;
}
