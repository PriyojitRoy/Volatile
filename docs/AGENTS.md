# Conventions for contributors and coding agents

[CONTRIBUTING.md](../CONTRIBUTING.md) walks through building, testing, SPRT testing and opening a pull request. This page holds the conventions behind those steps. The [architecture guide](ARCHITECTURE.md) shows where each behaviour lives, and the [contribution scope](CONTRIBUTION_SCOPE.md) lists open work. Discuss substantial changes in an issue or discussion before implementing them.

## Code and ownership

Keep related behaviour together. Use RAII for owned resources and prefer stack storage when its lifetime fits the job. Board mutation belongs in the position and move code. Each search worker owns its stack and heuristics. Keep UCI output outside the recursive search and tuning-only bookkeeping outside the normal HCE path.

Use the existing include-guard style. Register new implementation files in the nearest CMake target and use the existing constant declarations when a value is shared across translation units. Keep files within the project’s 700-line guideline. A split should give each file a clear responsibility. Preserve the formatting of surrounding code, keep unrelated edits out of the patch, and run `make format` (using the `clang-format` version pinned in `requirements-sys.txt`) before opening a pull request. It also adds the license header, built from `LICENSE`, to any C++ file that lacks it. Comment design decisions, trade-offs and pitfalls rather than what a line already says, and mark unfinished work with `TODO:`. Project-specific agent skills can live under `.agent/`.

## Verify a change

Build and check both evaluation backends when changing engine code. Use distinct build directories for HCE and NNUE. Configure the NNUE regression build with `-DUSE_NNUE=ON -DBUILD_TESTING=ON`. [CONTRIBUTING.md](../CONTRIBUTING.md) gives the HCE, NNUE and tuner commands.

Run `./Volatile bench` on a Release build. The bench searches to a fixed depth on one thread, so a change that keeps `main`'s bench leaves that search unchanged and needs no SPRT, unless it touches time management or the threaded search (`TimeManager`, `TimeManagerConstants`, `Search.cpp`/`Search.hpp` or `CommandGo.cpp`), which the bench cannot measure; for those, a maintainer's `no-functional-change` label waives the SPRT when play is unchanged. A change that alters the bench, as every search or evaluation change does, or touches those files, needs accepted sequential probability ratio tests (SPRTs) before it is merged: STC at 10+0.1, then LTC at 20+1. The bounds are `[0, 5]` in both stages for a change meant to gain Elo, `[-5, 0]` in both for a change that only must not lose, and `[0, 5]` at STC with `[-5, 0]` at LTC for a change whose gain lies at short time controls, such as time management aimed at fast games; explain that choice in the pull request.

Run them on OpenBench with `python3 scripts/openbench.py sprt <branch>`, as described in [OPENBENCH.md](OPENBENCH.md), or locally. For a local run, build the unmodified `main` into `build_base/` and the candidate into `build/`, with the same compiler, Release flags, evaluator and hardware settings, and record both revisions. Configure and build `build_tests/` with `BUILD_TESTING=ON`, check the runner, opening book and tablebase paths in [RunSPRT.cpp](../tests/RunSPRT.cpp) for your machine, and run `./build_tests/run_sprt` from the repository root. The runner plays both stages and writes a separate log for each; read the verdict at the end of each log.

## Commit format

Keep each task in one cohesive commit after review. Use a short subject with a scope or type (`search: ...`), a blank line, and bullets explaining the changes and their purpose. End the message with, in this order:

1. the accepted SPRT results, only for a change that needed an SPRT, pasted exactly as `sprt` printed them or as the two final result blocks of `run_sprt`;
2. `Bench: <nodes>`;
3. any `Closes #<issue>` lines, followed directly by `Signed-off-by: Name <email>`.

OpenBench tests pushed commits, so add its results afterwards with `git commit --amend` and `git push --force-with-lease`; the code and the bench do not change. [CONTRIBUTING.md](../CONTRIBUTING.md) shows a complete message.

A pull request repeats the SPRT results in its description, where CI checks them together with the `Bench:` line of every commit. Maintainers merge with *Create a merge commit* and put `Bench: <nodes>` in the merge commit's description.
