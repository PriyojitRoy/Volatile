# Contributing to Volatile

Start with the [README](../README.md) for build instructions and the [architecture guide](ARCHITECTURE.md) to find the code responsible for a behaviour. The [contribution guide](CONTRIBUTION_SCOPE.md) lists open work. Discuss substantial changes in an issue or discussion before implementing them.

## Code and ownership

Keep related behaviour together. Use RAII for owned resources and prefer stack storage when its lifetime fits the job. Board mutation belongs in the position and move code. Each search worker owns its stack and heuristics. Keep UCI output outside the recursive search and tuning-only bookkeeping outside the normal HCE path.

Use the existing include-guard style. Register new implementation files in the nearest CMake target and use the existing constant declarations when a value is shared across translation units. Keep files within the project’s 700-line guideline. A split should give each file a clear responsibility. Preserve the formatting of surrounding code and keep unrelated edits out of the patch. Project-specific agent skills can live under `.agent/`.

## Verify a change

Build and check both evaluation backends when changing engine code. Use distinct build directories for HCE and NNUE. Configure the NNUE regression build with `-DUSE_NNUE=ON -DBUILD_TESTING=ON`. The [README](../README.md) gives the corresponding HCE and tuner commands.

Search and evaluation changes also require an accepted sequential probability ratio test (SPRT) before committing. Build the unmodified main-branch baseline into `build_base/` and the candidate into `build/`. Give both builds the same compiler, Release flags, evaluator and hardware settings. Record both revisions.

Configure and build `build_tests/` with `BUILD_TESTING=ON`. Check the runner, opening book and tablebase paths in [RunSPRT.cpp](../tests/RunSPRT.cpp) for your machine. Run `./build_tests/run_sprt` from the repository root when ready to start the matches. The runner plays at 10+0.1 and 20+1 and writes separate logs. Read the SPRT verdict in each log. The same two stages can run on OpenBench instead: `python3 scripts/openbench.py sprt <branch>` runs both and prints the results, as described in [OPENBENCH.md](OPENBENCH.md). A pull request whose bench differs from `main` must include both accepted results in its description; CI checks this and the `Bench:` lines.

## Commit format

Keep each task in one cohesive commit after review. Use a short subject with a scope or type, a blank line, and bullets explaining the changes and their purpose. Sign off with your name and email. For a search or evaluation change, paste the exact accepted SPRT output after the sign-off.
