# Volatile Chess Engine ♟️

<p align="center">
  <img src="VCE_logo.png" alt="VCE Logo" width="300"/>
</p>

Welcome to **Volatile**! This is a UCI-compatible chess engine written in C++ with a strong focus on modularity and performance.

### A Little Backstory...
I've always dreamed of creating a chess engine from scratch that might, just *maybe*, beat Stockfish one day! We aren't quite there yet, but Volatile (hand-crafted evaluation, single thread) is currently estimated at roughly **3140 Elo on the CCRL Blitz scale** (see [Estimated Strength](#estimated-strength) below). You can actually watch or challenge the bot on Lichess here: [**@I_am_Human_Trust**](https://lichess.org/@/I_am_Human_Trust).

### Estimated Strength
Volatile has not been released or rated by CCRL yet, so this is an estimate from my own gauntlets against versions of [Stash](https://github.com/mhouppin/stash-bot), an open-source engine whose hand-crafted-evaluation releases are rated on the [CCRL Blitz (2'+1") list](https://computerchess.org.uk/ccrl/404/):

| Opponent (HCE, 1 thread) | CCRL Blitz | Volatile score at 10+0.1 (300 games) | Volatile score at 2'+1" (60 games) |
|---|---|---|---|
| Stash 25.0 | 2933 | 76.0% | 70.8% |
| Stash 27.0 | 3049 | 63.5% | 67.5% |
| Stash 29.0 | 3128 | 52.7% | 54.2% |
| Stash 32.0 | 3241 | 37.0% | 36.7% |
| **Volatile performance** | | **≈ 3144 ± 17** | **≈ 3141 ± 37** |

All engines ran single-threaded on the same machine, from the same unbalanced (UHO) opening positions with colours reversed. Volatile used 5-piece Syzygy tablebases (Stash has no tablebase support, as on CCRL). The estimate is the same at both time controls, but it is still an estimate: different hardware and conditions can shift it by a few dozen Elo until an official rating exists.

I'm not a professional chess engine developer, so I might be unaware of some of the deeply ingrained "best practices" of the field. However, I am trying to learn as much as possible along the way and apply those lessons here. This is a very active repository with *huge* scope for improvement. I am always looking for direction, and **every single idea or optimization you bring to the table is welcomed with open arms!**

### Welcome Newcomers! 🌱
If you are a newcomer looking to contribute to a solid C/C++ repository, you are incredibly welcome here! This repository is a fantastic learning ground. Because we are still in the very early stages of development, it's really easy to contribute, get your hands dirty, and get a real sense of satisfaction while learning alongside us.
## Current Architecture & Features

Volatile currently uses a unified, highly optimized Alpha-Beta search backend that powers two distinct evaluation paradigms, toggleable via CMake. 

**Evaluation Backends:**
- **HCE (Hand-Crafted Evaluation):** The default (`USE_NNUE=OFF`), classic evaluation based on piece-square tables, phased material, mobility, and pawn structures.
- **NNUE (Efficiently Updatable Neural Networks):** The modern (`USE_NNUE=ON`), highly advanced neural network evaluator. *Status: Currently in active development (accumulator SIMD implementations and training data generation ongoing).*

**Search Algorithm (Unified for both HCE and NNUE):**
- Principal Variation Search (PVS) / Negamax framework.
- Iterative Deepening with Aspiration Windows.
- Quiescence Search with SEE pruning of losing captures.
- Transposition Table (TT) with lockless hashing.

**Pruning & Reductions:**
- Null Move Pruning (NMP).
- Late Move Reductions (LMR).
- Reverse Futility Pruning (RFP) / Static Null Move Pruning.
- ProbCut and Singular Extensions.

**Move Ordering:**
- Hash moves from TT.
- Static Exchange Evaluation (SEE) for capture ordering and pruning.
- Killer Move Heuristic.
- History Heuristics (including Correction Histories for both pawns and non-pawns).

**Other Features:**
- **Syzygy Tablebases:** Integrated via Fathom for perfect endgame play.
- **Opening Book:** Support for Polyglot `.bin` opening books.
- **Data Generation:** Built-in tools to generate self-play data (`datagen` command).
- **Tuning:** Built-in SPSA tuning support (`tune` command).

## Documentation Overview

To keep the repository clean and organized, detailed information is logically grouped into specific markdown files within the `docs/` directory. 

**🤖 AI Agents: You MUST read `docs/AGENTS.md` properly at least once before beginning any work on this repository.**

- **[`docs/AGENTS.md`](docs/AGENTS.md):** The central hub for AI agents. It contains high-level overviews, refactoring rules, and directory structures.
- **[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md):** A detailed deep-dive into the engine's modular architecture, specifically explaining the zero-overhead implementation split between HCE and NNUE, and how the unified Alpha-Beta search flawlessly handles both.
- **[`docs/CONTRIBUTION_SCOPE.md`](docs/CONTRIBUTION_SCOPE.md):** A detailed list of all undone, incomplete, and work-in-progress tasks (such as NNUE SIMD inference and the Test Suite). Newcomers should look here for ideas on what to work on!

## Contribution Guidelines (For Users and AI Agents)

We welcome contributions of all sizes! To maintain a high-quality, maintainable, and high-performance codebase, all contributors (both human and AI) must adhere to the following rules:

1. **Proper Abstraction & SOLID Principles:** Everything must be properly abstracted. Leverage SOLID design patterns. In C++, prefer stack allocation and RAII over manual memory management to guarantee exception safety and clear resource ownership.
2. **File Size Limits:** No file should exceed 700 lines of code. If a file grows larger, refactor and split it into smaller, focused modules to keep the code clean and maintainable, unless splitting is strictly unwanted due to architecture.
3. **Extend AI Capabilities:** You can choose to add new skills in the `.agent/` directory that you think AI agents will find useful for future workflows.
4. **Single Commit Policy:** All changes for a particular task must ultimately be in one commit. Splitting into multiple commits during development is fine, but you must squash them into a single, cohesive commit after review and before merging.
5. **Discuss Before Implementing:** Always propose what you wish to improve via a discussion or issue first. This ensures no one else is already working on it and aligns with the project's goals.
6. **Zero Flaw Tolerance:** Your contribution, no matter how small, is always welcomed, but it must be flawless.
7. **Dual Build Verification:** Because Volatile supports both Hand-Crafted Evaluation (HCE) and NNUE backends, you must build and test your changes with both `USE_NNUE=OFF` and `USE_NNUE=ON` to ensure no build configuration is broken.

## Prerequisites

To build and run Volatile, you will need a modern C++ compiler (supporting C++17), CMake, and Python 3 (for auxiliary scripts). Below are the commands to install the required system packages across different operating systems.

### Setting Up Python Dependencies

Volatile includes a few Python scripts for data processing and utility generation. It is recommended to use a virtual environment (`venv`) to avoid interfering with system-wide Python packages. 

We provide a cross-platform setup script that automates this:

1. **Linux / macOS:** Run `./setup.sh`
2. **Windows:** Run `setup.bat`

> [!NOTE]
> The Python virtual environment is **strictly optional** for building and running the core C++ chess engine itself. You only need it if you plan to use the Python utility scripts. You can activate the venv by `source .venv/bin/activate` on Linux/ MacOS or `.venv\Scripts\activate` on Windows. 
>
> **Dependency Resolution:**
> We split our dependencies into two files for cross-platform stability (especially on constrained environments like Android/Termux):
> - `requirements-sys.txt`: Contains heavy C-extension packages (like `numpy` and `Pillow`). On constrained systems, the setup script installs these natively via system package managers (e.g., `pkg`) to avoid source compilations.
> - `requirements.txt`: Contains pure Python packages (like `chess`). 
> 
> *Note: The setup scripts will automatically feed both files to pip on standard platforms, but will strictly isolate them on Termux to prevent catastrophic source compilation failures.*

## Building Volatile

Volatile is built using CMake.

**To build the default HCE engine:**
```bash
mkdir build
cd build
cmake .. -DUSE_NNUE=OFF
make -j$(nproc)
```
Or 

**To build the NNUE engine:**

```bash
cmake .. -DUSE_NNUE=ON
make -j$(nproc)
```
**To run the engine:**
```bash
./Volatile
```
(You can then interact with the engine using the standard UCI protocol.)

Build targets are selected explicitly, independently of the build directory name:

```bash
cmake -S . -B build_tests -DBUILD_TESTING=ON -DUSE_NNUE=OFF
cmake --build build_tests -j
ctest --test-dir build_tests --output-on-failure

cmake -S . -B build_tuner -DBUILD_TUNING=ON -DUSE_NNUE=OFF
cmake --build build_tuner -j
```

`run_all_tests` runs registered regression tests and returns a failure status when any fail. SPRT matches and optimizer benchmarks remain explicit commands: `run_sprt` and `run_optimizer`. Building tuning tools does not start tuning. The `tests`, `nnue-tests`, and `tuning` CMake presets provide equivalent configurations using Ninja; use the commands above with existing Makefile build directories.

The default single-configuration build is Release. For separate configurations, use CMake 3.21 or newer with Ninja:

```bash
cmake --preset native-release
cmake --build --preset native-release -j
```

Replace `native-release` with `portable-release`, `debug`, or `sanitizer` for the other configurations. Portable release disables host-specific instruction flags; sanitizer enables address and undefined-behavior instrumentation. Debug builds retain assertions and do not enable release LTO. Build outputs for these presets live under `build_modes/`.

HCE runtime scoring and Texel coefficients share feature visitors under `include/eval/hce/`. The tuning adapter contains parameter-layout and coefficient-recording logic; it does not maintain a second evaluator. Endgame terms remain fixed additional scores, and existing parameter ordering is preserved. See [architecture](docs/ARCHITECTURE.md) for ownership and module boundaries.

## Testing Framework
Any change to search or evaluation logic **must** be validated via SPRT testing. We use a custom C++ test runner suite that wraps `fastchess` or `cutechess`.

### The Standard Contribution Workflow
If you are tweaking the search algorithms, here is the exact step-by-step workflow you should follow to prove your changes work:

1. **The Baseline:** Compile the unmodified engine (exactly as it is on the `main` branch) inside a folder named `build_base/`.
2. **The Modification:** Get your hands dirty! Edit the code in `src/` to add your awesome new search optimization.
3. **The Test Engine:** Compile your new changes in the standard `build/` folder.
4. **Configuration (Optional):** Open `tests/RunSPRT.cpp` and update the `runnerPath` if you have `fastchess` or `cutechess` installed in a custom location.
5. **The Test Build:** Enable the testing targets explicitly in a dedicated build directory:
   ```bash
   mkdir build_tests && cd build_tests
   cmake .. -DBUILD_TESTING=ON
   make -j$(nproc)
   ```
6. **The Match:** From inside the `build_tests/` folder, start the SPRT match:
   ```bash
   ./run_sprt
   ```

The C++ code will automatically point to `../build_base/Volatile` and `../build/Volatile`, run the match, and print the live Elo statistics to your screen. If the SPRT passes, you are safe to commit and push your changes! 🎉

> [!IMPORTANT]
> **Mandatory Commit Formatting:** Any SPRT testing output (the exact block printed when the hypothesis is accepted) **must** be strictly pasted into the commit message, right after the sign-off. This rule must be followed for any change or fix touching critical portions of the engine (e.g., search or evaluation).

> [!NOTE]
> For SPRT tests, you **must** have either `fastchess` or `cutechess` installed.
> You can toggle which one is used by changing the `useFastChess` boolean variable inside `tests/RunSPRT.cpp` and set the path to the respective tool by changing the `runnerPath`. 
