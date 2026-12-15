# Contributing to Volatile

Thanks for helping. This guide walks through everything a change needs, from the first build to
a merged pull request. For testing playing strength, [docs/OPENBENCH.md](docs/OPENBENCH.md) is
the detailed reference; this page tells you when and how to use it.

Before working on something large, open an issue or a discussion so we can agree on the
approach. [docs/CONTRIBUTION_SCOPE.md](docs/CONTRIBUTION_SCOPE.md) lists work that would help.

## The short version

1. Fork and clone the repository, and create a branch for your change.
2. Build the engine in Release mode and run the tests.
3. Commit with the `Bench:` line from `./Volatile bench` and a sign-off, and push the branch.
4. If the bench differs from `main`'s, or the change touches time management or the threaded
   search, it affects how the engine plays: run the STC and LTC SPRTs, and add the results to the
   commit message.
5. Open a pull request with the results in its description. The template and CI tell you if
   anything is missing.

The sections below explain each step.

## 1. Get the code and the tools

You need Linux (WSL works), `git`, CMake 3.13 or newer, `make`, a C++17 compiler (`g++` or
`clang++`) and `python3` with `venv`. The Texel tuner needs a C++20 compiler. `clang-format` is
optional for building and is pinned in [`requirements-sys.txt`](requirements-sys.txt) for
contributors.

```sh
git clone https://github.com/<you>/Volatile
cd Volatile
./setup.sh        # optional: checks the tools and creates .venv for the Python utilities
```

The clone is large (about 1.5 GB), because it includes the 3-4-5 piece Syzygy tablebases
(`syzgy345/`), opening books (`uho/`) and data files used for testing. Use `git clone`: GitHub's
*Download ZIP* leaves these three folders out (see `.gitattributes`), which keeps the downloads
OpenBench workers build from at about 1 MB.

## 2. Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DUSE_NNUE=OFF
cmake --build build --parallel
```

The engine is `build/Volatile`. `make` in the repository root does the same and copies it to
`./Volatile`.

- **Always build Release.** CMake remembers the build type per directory, and a Debug engine is
  several times slower. The configure step prints a warning when a directory is set to Debug.
- **`-DNATIVE_ARCH=OFF`** builds an engine that runs on any x86-64 CPU, for sharing binaries. The
  default uses every instruction your CPU has.
- **`-DUSE_NNUE=ON`** builds the experimental NNUE version. Its network loader and forward pass
  are placeholders, so it is only for development; the handcrafted evaluation (HCE) is the
  real engine.

## 3. Run it

Volatile speaks UCI, so any chess GUI (Cute Chess, Arena, En Croissant, ...) can load
`build/Volatile`. To try it in the terminal, start it and type:

```text
uci
isready
position startpos moves e2e4 e7e5
go depth 12
quit
```

The `uci` reply lists the options: `Threads`, `Hash` (MiB), `SyzygyPath`, `BookPath` (Polyglot)
and `Move Overhead`.

## 4. Test

```sh
cmake -S . -B build_tests -DCMAKE_BUILD_TYPE=Release -DUSE_NNUE=OFF -DBUILD_TESTING=ON
cmake --build build_tests --parallel
ctest --test-dir build_tests --output-on-failure
```

The regression tests cover move generation, search and evaluation. When you change engine code,
also check that the NNUE build still compiles and passes, in its own directory:

```sh
cmake -S . -B build_nnue_tests -DCMAKE_BUILD_TYPE=Release -DUSE_NNUE=ON -DBUILD_TESTING=ON
cmake --build build_nnue_tests --parallel && ctest --test-dir build_nnue_tests
```

## 5. Bench

```sh
./build/Volatile bench
```

`bench` searches 26 fixed positions to a fixed depth on one thread and ends with
`<nodes> nodes <nps> nps`. The node count is a fingerprint of how the engine searches a position:

- **Same number as `main`:** the search is unchanged (a refactor, a speed-up, documentation), and
  no SPRT is needed, except for the time and thread code below.
- **Different number:** the engine plays differently, and the change must prove itself in an
  SPRT before it is merged.
- **Time management and threads are the exception.** A fixed-depth, single-thread search cannot
  see how the engine spends its clock or how its threads work together. A change to
  `TimeManager`, `TimeManagerConstants`, `Search.cpp`/`Search.hpp` or `CommandGo.cpp` can
  change play with the same bench, so it always needs an SPRT. CI recognises these files and
  ignores changes to their comments, whitespace and `#include` lines.

Every commit message ends with this number as `Bench: <nodes>` (see step 8). It is the same on
every x86-64 CPU, so CI recomputes it and compares.

## 6. Measure strength with an SPRT

An SPRT plays games between your version and `main` until it is statistically sure whether your
change gains Elo (*H1 accepted*) or not (*H0 accepted*). Volatile runs two stages: STC at 10+0.1,
then LTC at 20+1. Only a change that passes both is merged. The bounds depend on what the change
is meant to do:

- **Gain Elo** (the default): `[0, 5]` in both stages.
- **Only not lose**, such as a simplification or a cleanup that changes the bench: the
  non-regression bounds `[-5, 0]` in both stages (`--non-regression`).
- **Gain at short time controls and not lose at long ones**, such as time management aimed at
  fast games: `[0, 5]` at STC and `[-5, 0]` at LTC (`--ltc-non-regression`). Explain the choice
  in the pull request. `--stc-non-regression` does the opposite.

**On OpenBench (recommended).** Push your branch, then:

```sh
python3 scripts/openbench.py setup            # once
python3 scripts/openbench.py sprt <branch>    # STC, then LTC; prints the results
```

`setup` installs a private OpenBench server beside the repository and creates your account.
`sprt` starts everything, runs both stages, waits, and prints a block to paste into your pull
request. It takes from under an hour for a large gain to a day or more for a change worth only
a few Elo. [docs/OPENBENCH.md](docs/OPENBENCH.md) explains the
other commands, the settings and what to do when something goes wrong.

**Locally, without OpenBench.** `tests/RunSPRT.cpp` plays both stages with fastchess:

1. Build fastchess so that it sits at `../fastchess/fastchess`, next to this repository.
2. Build the unmodified `main` into `build_base/` and your change into `build/`, both Release,
   with the same compiler and options.
3. Build `build_tests/` as in step 4, then run `./build_tests/run_sprt` from the repository root.
4. Read the verdict at the end of each log in `build_tests/sprt_results/`.

Either way, stop other heavy work while it runs. The OpenBench worker uses all but two CPU
threads and `run_sprt` plays 10 games at once; games that compete for a core lose time and add
noise.

## 7. Tuning

**Evaluation weights (Texel).** The HCE weights are fitted to about 10 million labelled
positions with [Gediminas Masaitis's texel-tuner](https://github.com/GediminasMasaitis/texel-tuner):

```sh
python3 scripts/texel.py check      # shows what is in place and what is missing
python3 scripts/texel.py run        # tunes, then commits the new weights on texel/<date>
git push -u origin texel/<date>
python3 scripts/openbench.py sprt texel/<date>
```

`run` clones texel-tuner next to the repository (`../texel-tuner`) if it is missing, writes the
current weights to `tune/input_params.yml`, builds the tuner, fits all 987 weights, writes them
into `src/eval/hce/EvaluateConstants.cpp`, rebuilds the engine, runs the bench and commits on a
new branch. Your checkout must have no uncommitted changes. A full run on all the data takes a
few hours and several GB of memory. It shows its progress, and Ctrl+C stops it cleanly after the
tuner's next save (every 100 epochs), keeping the values reached so far.

| Option | Does |
|---|---|
| `--epochs N` | Stop after N epochs instead of 30,000. |
| `--data FILE ...` | Tune on these EPD files instead of all of `tune/*.epd`. |
| `--selfplay` | Tune on the self-play positions in `tune/selfplay/` (see below). |
| `--branch NAME` | Name the new branch, instead of `texel/<date>`. |
| `--no-commit` | Update the files on the current branch, without a branch or commit. |

The training data is not in the repository because of its size. Put the Ethereal training
positions (`Ethereal_10M_part*.epd`, `quiet-labeled.epd`) in `uho/Texel-tuning/`; `run` turns
them into the chunks `tune/tuning_dataset_*.epd` the tuner reads, and `texel.py data` does only
that. Underneath, `run` uses `scripts/extract_params.py`, `build_tuner/run_texel_tuner` and
`scripts/apply_params.py`. `./build_tuner/run_texel_tuner --validate heldout.epd <K>` scores the
compiled weights on positions the tuner has not seen.

**Texel data from self-play.** Instead of the Ethereal positions, the weights can be fitted to
Volatile's own games:

```sh
python3 scripts/texel.py selfplay --games 100000                         # about 1M positions
python3 scripts/texel.py selfplay --games 100000 --stockfish stockfish   # labels blended with Stockfish
python3 scripts/texel.py run --selfplay
```

`selfplay` builds the engine and runs `Volatile selfplay`: the engine plays itself at a fixed
node budget per move (`--nodes`, default 5000, varied by 10% so games do not repeat) from the
initial position plus `--random` random moves (default 8), or from `--book`. Openings the first
search scores as lopsided are discarded, and games are adjudicated once the score is decisive or
dead even. From each game it keeps `--samples` (default 10) quiet positions, not in check and
with a quiet best move, labelled with the game result, in `tune/selfplay/selfplay_<date>.epd`
(ignored by git). With `--stockfish PATH`, each label becomes `--weight` (default 0.5) times the
game result plus the rest times Stockfish's expected score from its win/draw/loss model
(`--sf-nodes`, default 20000, per position). On 4 threads it plays about 70,000 games an hour;
Stockfish scores a million positions in about half an hour on 11 threads. `--validate` accepts only
labels of 0, 0.5 and 1, so it can score plain self-play files but not blended ones.

**Search and time parameters (SPSA)** are tuned on OpenBench, with the same setup as the SPRT:

```sh
python3 scripts/openbench.py tune <branch> time     # or: search; runs the tune and prints the values
python3 scripts/openbench.py apply <id>             # commits the tuned values on the branch tuned/<id>
```

Then push `tuned/<id>` and SPRT it like any change (step 6). A tune takes about 11 hours on 10
threads. The parameter sets live in `tune/spsa/`, and the
[SPSA section of docs/OPENBENCH.md](docs/OPENBENCH.md#tuning-parameters-with-spsa) explains them,
the options and how to write your own set.

**NNUE data.** `./build/Volatile datagen <openings.epd> <output.bin> <games>` has Stockfish play
itself and records positions in a packed binary format, for future NNUE training. Texel data
comes from `texel.py selfplay` instead (step 7).

## 8. Commit

Keep one task per commit. A commit message has a short subject with a type or scope, a blank
line and bullets that explain what changed and why. It ends with, in this order: the SPRT
results (only when an SPRT was needed), `Bench: <nodes>`, any `Closes #<issue>` lines, and your
sign-off:

```text
search: reduce late quiet moves less when the position is improving

- Lower the LMR reduction by one ply for quiet moves in improving
  positions, which were pruned too eagerly at high depth.

STC 10.0+0.10, bounds [0.00, 5.00]: H1 accepted
Elo: 4.52 +/- 2.61, Games: 21000, Wins: 5242, Losses: 4969, Draws: 10789
Ptnml(0-2): [180, 2381, 5106, 2652, 181], LLR: 2.95 (-2.94, 2.94)

LTC 20.0+1.00, bounds [0.00, 5.00]: H1 accepted
...

Bench: 1234567

Closes #12
Signed-off-by: Your Name <you@example.com>
```

- Paste the SPRT results exactly as `sprt` printed them, or the two final result blocks of
  `run_sprt`. Leave them out when no SPRT was needed.
- OpenBench tests a pushed commit, so the results come after it: once both stages pass, add them
  with `git commit --amend`, then `git push --force-with-lease`. Only the message changes; the
  code and the bench stay the same. A local `run_sprt` tests your build before you commit, so
  you can include its results right away.
- `Closes #<issue>` closes the issue when the change reaches `main`.
- `git commit -s` adds the `Signed-off-by` line from your git name and email.

## 9. Open a pull request

Push the branch to your fork and open a pull request against `main`. The template asks for:

- **What it changes** and which issue it closes.
- **Bench:** the number from step 5.
- **SPRT:** the same results as in the commit message, when an SPRT was needed.

CI then builds the engine, runs the tests and checks that every commit has a `Bench:` line and
that it matches the code. If the bench differs from `main`'s, or the change touches time
management or the threaded search, it also requires two accepted SPRT results in the
description. Editing the description reruns the check. A change that touches time or thread
code but keeps the bench and does not change play (a refactor, a log message) can get the
`no-functional-change` label from a maintainer instead, which waives the SPRT; it never applies
when the bench changed.

A maintainer reviews the change and merges it with **Create a merge commit**, putting
`Bench: <nodes>` in the merge commit's description so that `main`'s newest commit always records
its bench. A merge commit keeps your commits and their messages as they are; *Rebase and merge*
would rewrite them with new hashes and *Squash and merge* would fold them into one.

## Command-line tools

Each tool lists its commands and options with `-h`, for example
`python3 scripts/openbench.py -h` or `python3 scripts/texel.py run -h`.

| Tool | For |
|---|---|
| `scripts/openbench.py` | SPRT tests and SPSA tunes on a private OpenBench instance (steps 6 and 7) |
| `scripts/texel.py` | Texel tuning of the evaluation weights (step 7) |
| `scripts/check_bench.py` | The pull request check CI runs: benches and SPRT results (step 9) |
| `scripts/bench_history.py` | Prints the bench recorded for a commit or branch |

## Code style

- Format all C++ code with the `clang-format` version pinned in [`requirements-sys.txt`](requirements-sys.txt) using [`.clang-format`](.clang-format) before every pull request:
  ```sh
  make format          # or: cmake --build build --target format
  make format-check    # verify formatting without modifying files
  ```
- New C++ files get the license header from [`LICENSE`](LICENSE) on `make format`; don't copy it in by hand.
- Keep files under about 700 lines; when splitting, give each file one clear responsibility.
- Register new source files in the nearest `CMakeLists.txt`.
- Comment the non-obvious: design decisions, trade-offs and pitfalls, not what a line already
  says.

[docs/AGENTS.md](docs/AGENTS.md) has the full conventions, and
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) explains where each part of the engine lives.

## Where to look

| Document | For |
|---|---|
| [README.md](README.md) | What Volatile is, its strength, and the quickest way to build and play |
| [docs/OPENBENCH.md](docs/OPENBENCH.md) | SPRT testing and SPSA tuning on OpenBench |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | How the code is organised |
| [docs/CONTRIBUTION_SCOPE.md](docs/CONTRIBUTION_SCOPE.md) | Open work and ideas |
| [docs/AGENTS.md](docs/AGENTS.md) | Detailed code and commit conventions |

By contributing, you agree that your work is released under the project's
[MIT License](LICENSE).
