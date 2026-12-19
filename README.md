# Volatile Chess Engine

<p align="center"><img src="VCE_logo.png" alt="Volatile Chess Engine logo" width="240"></p>

I started Volatile because I wanted to build a chess engine from scratch and see how far I could take it. Today it plays through UCI, with a handwritten evaluator that weighs material, mobility, king safety and the chances of converting an endgame. You can play the engine on Lichess at [@I_am_Human_Trust](https://lichess.org/@/I_am_Human_Trust).

## Build and play

From the repository root, use CMake and a C++17 compiler to build the default handcrafted engine (HCE). These commands assume a Linux shell and a single-configuration generator. The engine itself needs no Python environment.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DUSE_NNUE=OFF
cmake --build build --parallel
./build/Volatile
```

In a chess GUI, add `build/Volatile` as a UCI engine. To try it directly, enter the following commands in the running engine and wait for `bestmove` after the search. Type `quit` to exit.

```text
uci
isready
position startpos moves e2e4 e7e5
go depth 8
```

The `uci` response lists the available settings. `Threads` defaults to one and `Hash` to 64 MiB. `BookPath` accepts Polyglot books, `SyzygyPath` points to your tablebases, and `Move Overhead` reserves milliseconds for communication with the GUI. For an executable you plan to move to another machine, configure with `-DNATIVE_ARCH=OFF`. CMake remembers the build type in each directory, so set Release explicitly when preparing a match.

## Estimated strength

I estimated Volatile’s single-thread HCE strength at **about 3140 on the CCRL Blitz scale** using four versions of [Stash](https://github.com/mhouppin/stash-bot) as opponents. The reference ratings below are the [CCRL Blitz ratings](https://computerchess.org.uk/ccrl/404/) used for that comparison. Volatile’s figures are local performance estimates.

| Opponent (HCE, 1 thread) | CCRL Blitz | Volatile score at 10+0.1 (300 games) | Volatile score at 2'+1" (60 games) |
|---|---|---|---|
| Stash 25.0 | 2933 | 76.0% | 70.8% |
| Stash 27.0 | 3049 | 63.5% | 67.5% |
| Stash 29.0 | 3128 | 52.7% | 54.2% |
| Stash 32.0 | 3241 | 37.0% | 36.7% |
| **Volatile performance** | | **≈ 3144 ± 17** | **≈ 3141 ± 37** |

Both sides played on the same machine, with colours reversed for each UHO opening. Volatile used five-piece Syzygy tablebases. The two columns cover 300 and 60 games **per opponent**, respectively. The agreement across time controls is encouraging, though the opponents all belong to the same engine family.

## How it plays

Volatile deepens its search one ply at a time and reports the principal variation through UCI. A staged move picker tries promising moves early, using the transposition table, exchange evaluation and move histories. The time manager watches how often the best move changes and whether its score is falling. With multiple threads, Lazy SMP workers search the same position and share the transposition table.

The HCE backend is the one used for the results above. The experimental NNUE build shares the same search. Its network loader and forward pass are still placeholders. See the [architecture guide](docs/ARCHITECTURE.md) for the code layout and the [list of open work](docs/CONTRIBUTION_SCOPE.md) for where contributions would help.

## Regression tests and matches

```sh
cmake -S . -B build_tests -DCMAKE_BUILD_TYPE=Release -DUSE_NNUE=OFF -DBUILD_TESTING=ON
cmake --build build_tests --parallel
ctest --test-dir build_tests --output-on-failure
```

CTest covers move generation, search and evaluation. Playing-strength comparisons use a separate match runner. [CONTRIBUTING.md](CONTRIBUTING.md) walks through building, testing, SPRT testing, tuning and opening a pull request, and the [conventions](docs/AGENTS.md) give the details.

### Code formatting

All C++ sources and headers follow [`.clang-format`](.clang-format) using the `clang-format` version pinned in [`requirements-sys.txt`](requirements-sys.txt) (optional for building, installed by `setup.sh` / `setup.bat` or `pip install -r requirements-sys.txt`). Always run the formatter before opening a pull request:

```sh
make format          # or: cmake --build build --target format
make format-check    # verify formatting without modifying files
```

`make format` also gives every C++ file the license header, built from [`LICENSE`](LICENSE), and `make format-check` fails on a missing or outdated one. Edit `LICENSE`, never the headers by hand.

## Bench and OpenBench

```sh
make                 # Release HCE build at ./Volatile, a wrapper around the CMake build
./Volatile bench     # fixed search of 26 positions; the last line is "<nodes> nodes <nps> nps"
```

The bench node count changes whenever a commit changes how the engine searches a position, so every commit message records it as `Bench: <nodes>`. Time management and multi-threaded search are invisible to this fixed-depth, single-thread bench, so changes to them need SPRTs even when the number stays the same, unless a maintainer labels a pull request that does not change play `no-functional-change`. Together with the `Makefile` and the engine configuration in [docs/openbench/Volatile.json](docs/openbench/Volatile.json), it lets [OpenBench](https://github.com/AndyGrant/OpenBench) build and test Volatile. `python3 scripts/openbench.py sprt <branch>` runs the STC and LTC tests of a pushed branch on a private OpenBench instance; [docs/OPENBENCH.md](docs/OPENBENCH.md) explains the setup, the pull request checks and SPSA tuning.

## Tuning and training data

Evaluation weights are fitted to labelled positions with the external [texel-tuner](https://github.com/GediminasMasaitis/texel-tuner), and search and time-management parameters are tuned with SPSA on OpenBench. Both end with a commit on a new branch, ready for an SPRT:

```sh
python3 scripts/texel.py run                         # Texel: evaluation weights
python3 scripts/texel.py selfplay                    # Texel data from Volatile's own games
python3 scripts/openbench.py tune <branch> time      # SPSA: time management (or: search)
python3 scripts/openbench.py apply <id>              # commit a finished SPSA tune
```

Every script explains its commands and options with `-h`. The training data is not in the repository because of its size: put the Ethereal training positions (`Ethereal_10M_part*.epd` and `quiet-labeled.epd`) in `uho/Texel-tuning/`. [CONTRIBUTING.md](CONTRIBUTING.md) (step 7) and [docs/OPENBENCH.md](docs/OPENBENCH.md#tuning-parameters-with-spsa) describe both in detail.

`texel.py selfplay` generates Texel training positions from Volatile's own games (`Volatile selfplay`), optionally labelled with Stockfish as well; `Volatile datagen <openings.epd> <output.bin> <games>` records Stockfish games in a binary format for future NNUE training. The Python utilities use [requirements.txt](requirements.txt) and [requirements-sys.txt](requirements-sys.txt). The repository also provides [setup.sh](setup.sh) and [setup.bat](setup.bat) for setting up the development environment.

## License and credits

Volatile’s original code and documentation are distributed under the [MIT License](LICENSE). When sharing a copy or a substantial portion, include the copyright and permission notice.

The Syzygy probing library includes work by Ronald de Man and basil. Its [Fathom notices](third_party/fathom/tbprobe.c) travel with the engine. The optional Texel target compiles source from an external tuner with its own GPLv3 license. Consult that checkout’s license when distributing the tuner.

Opening books, tablebases and training corpora have their own provenance and terms. Stefan Pohl describes the creation of his opening suite in the [UHO 2024 notes](uho/UHO_2024/ReadMe.txt). The standard Polyglot random-key table in `ConstantArrays.cpp` is used for book compatibility. The project license covers Priyojit Roy’s contributions in files containing external material.
