# Testing and tuning Volatile with OpenBench

[OpenBench](https://github.com/AndyGrant/OpenBench) is a server that queues SPRT tests and SPSA
tuning runs and hands them to worker machines. `scripts/openbench.py` runs a private instance on
your own machine, and tests and tunes the engine with a few commands. The [OpenBench wiki](https://github.com/AndyGrant/OpenBench/wiki)
is the reference for the server itself.

## Quick start

Requirements: Linux, `python3` with `venv`, `git`, `make`, `cmake` and `g++`.

```bash
python3 scripts/openbench.py setup              # once
python3 scripts/openbench.py sprt <branch>      # test a pushed branch against main
python3 scripts/openbench.py tune <branch> time # tune parameters; see "Tuning parameters with SPSA"
```

`python3 scripts/openbench.py -h` lists every command, and `<command> -h`, such as
`python3 scripts/openbench.py sprt -h`, shows its options with examples.

`setup` installs OpenBench next to this repository (`../OpenBench`), loads Volatile's
configuration and creates your account, already enabled and allowed to approve its own tests. It
saves your settings in `~/.config/volatile/openbench.conf`, readable only by you: the server
address, your account, worker threads (all cores but two) and the tablebases (`syzgy345`).
Running it again is safe; it reuses what exists and checks your password.

The worker plays one game per thread. To use fewer or more threads, change `threads = <n>` in
that file, then run `shutdown` and `start`; a running test continues with the new number. Leave
at least one or two threads free, because games that compete for a core lose time on the clock
and add noise. `worker -T <n>` overrides the setting for a worker run in the terminal.

`sprt` does the rest. It starts the server and a worker in the background, reads both benches
from the branches' commit messages, runs the STC test (10+0.1) and, if it passes, the LTC test
(20+1). It shows the progress while it waits and prints the results in the form pull requests and
commit messages use, then stops the server and worker again. Its exit code is 0 only when both
stages passed. Ctrl+C stops watching but leaves the test running; `watch <id>` picks it up again.

A run can be paused and continued later, even across a reboot. Run `shutdown` to pause: the games
stop and the tests keep their results on the server (only the few games being played are lost).
Running the same `sprt` command again later starts everything and continues where it stopped: it
finds the tests an earlier run started for the same commits, time control and bounds, skips an STC
stage that already passed, continues a stopped or unfinished test, and prints the combined
results at the end. `stop <id>` pauses a single test the same way. New commits on either branch
start new tests; `--new` starts new tests anyway, and `delete <id>` removes one for good.

| Command | Does |
|---|---|
| `sprt <branch> [base]` | STC, then LTC, against `main` or `base`. `--non-regression` uses the `[-5, 0]` bounds in both stages, for changes that only must not lose; `--ltc-non-regression` or `--stc-non-regression` uses them in one stage only (see CONTRIBUTING.md, step 6); `--stc <id>` reuses a given STC test; `--new` starts new tests instead of continuing those of an earlier run; `--keep-running` leaves the server and worker on; `--repo <url>` tests a branch on someone else's fork. |
| `status [id]` | Lists recent tests with their state, games and LLR, or shows one test. |
| `watch <id>` | Waits for a test to finish and prints its result. |
| `stop <id>`, `resume <id>`, `delete <id>` | Pause, continue or remove a test; running `sprt` again also continues a stopped test. |
| `test <branch> [--ltc]` | Creates a single test without waiting. `--non-regression` uses the `[-5, 0]` bounds; `--dry-run` shows the test without creating it. |
| `start`, `shutdown` | Start or stop the server and worker in the background. Logs go to `../OpenBench/logs/`. |
| `server`, `worker` | Run one of them in the current terminal instead. |
| `import` | Reloads the engine configurations in `docs/openbench/` into the server after they change. |
| `token` | Saves a GitHub token, for when GitHub's 60 requests an hour run out; `--remove` deletes it. See [Troubleshooting](#troubleshooting). |
| `tune <branch> <set>` | Tunes a parameter set with SPSA and prints the values; see [Tuning parameters with SPSA](#tuning-parameters-with-spsa). |
| `tune-watch <id>` | Waits for a tune to finish and prints its values. |
| `apply <id>` | Commits the values of a finished tune on a new branch, ready for `sprt`. |

The website at `http://127.0.0.1:8000` shows the same tests while the server runs. Stop the
worker (`shutdown`) before local matches such as `run_sprt`, since both want every core.

## Testing a change

1. Commit the change on its own branch. The message ends with the bench and the sign-off:

   ```bash
   make && ./Volatile bench | tail -n 1     # the number before "nodes"
   ```

   ```
   Bench: <that number>
   ```

2. Push the branch. Workers download the source from GitHub, so only pushed branches can be
   tested; `sprt` uses your `origin` remote, which may be a fork.
3. `python3 scripts/openbench.py sprt <branch>`.
4. If both stages pass, add the printed results to the commit message, above the `Bench:` line,
   with `git commit --amend`, and `git push --force-with-lease`. Only the message changes.
5. Open a pull request with the same results in the **SPRT** section of the template; CI checks
   them (below). The maintainer merges with **Create a merge commit** and puts the `Bench:` line
   in the merge commit's description. *Rebase and merge* rewrites every commit with new hashes,
   and *Squash and merge* folds them into one and loses their messages.

A change that keeps the bench, such as a refactor, a speed-up or documentation, needs no SPRT,
unless it touches time management or the threaded search (see [The bench number](#the-bench-number));
a maintainer can waive that with the `no-functional-change` label (see the pull request checks below).

### Example: from an idea to a pull request

```bash
git switch -c lmr-tweak
# ... edit the code ...
make && ./Volatile bench | tail -n 1            # say it prints 8312045 nodes ...
git commit -s -am "search: reduce less in improving positions

- Lower the LMR reduction by one ply for quiet moves in improving positions.

Bench: 8312045"
git push -u origin lmr-tweak
python3 scripts/openbench.py sprt lmr-tweak
```

While a stage runs, one line updates about every 30 seconds:

```text
[STC #2] games 1240  W 330  L 301  D 609  LLR 1.12 (-2.94, 2.94)  Elo +8.1 +/- 9.4
```

If STC fails, `sprt` stops and says the change should not be merged. If it passes, LTC starts
by itself. At the end `sprt` prints the results and stops the server and worker:

```text
STC 10.0+0.10, bounds [0.00, 5.00]: H1 accepted
Elo: 6.54 +/- 3.06, Games: 14820, Wins: 3916, Losses: 3637, Draws: 7267
Ptnml(0-2): [92, 1675, 3640, 1868, 135], LLR: 2.96 (-2.94, 2.94)

LTC 20.0+1.00, bounds [0.00, 5.00]: H1 accepted
...

Bench: 8312045
```

Paste the results above the `Bench:` line with `git commit --amend`, run
`git push --force-with-lease`, and open the pull request with the same results in its
description.

## Pull request checks

`.github/workflows/ci.yml` runs on every pull request and on every push to `main`:

1. Builds the engine with portable flags (the bench is the same on every x86-64 CPU) and runs the
   regression tests.
2. `scripts/check_bench.py` compares `./Volatile bench` with the `Bench:` line in the commit
   messages, and requires that line in every commit of the pull request.
3. If the bench differs from `main`'s, or the pull request changes time management or the
   threaded search, the engine plays differently, and the description must contain two accepted
   SPRT results ("H1 accepted"): the block from `sprt`, or the two final
   blocks of the local `run_sprt`. Editing the description runs the check again.
4. A maintainer can label a pull request `no-functional-change` when it touches time management
   or the threaded search without changing play, such as a refactor or a new log message. With
   the bench unchanged, the label waives the SPRT; a changed bench still needs one. Only people
   with triage or write access can add labels, and adding or removing one runs the check again.
   The repository needs the label once: `gh label create no-functional-change --description
   "Touches time or thread code without changing play; waives the SPRT check" --color c5def5`.

To make the check compulsory, the repository owner turns on branch protection once, under
*Settings → Rules → Rulesets → New branch ruleset*: target the default branch, enable *Restrict
deletions*, *Block force pushes*, *Require a pull request before merging* and *Require status
checks to pass* with the check **Build, test and bench**. Then nothing reaches `main` without
passing it. CI cannot run the SPRT itself (hours of games on many cores); the reviewer still
reads the pasted results before merging.

## The bench number

`./Volatile bench [depth]` searches 26 fixed positions to depth 13 (the default) on one thread,
with a fresh search per position, and ends with `<nodes> nodes <nps> nps`. The node count is a
fingerprint of how the engine searches: any change that alters it changes the engine's play;
refactors, comments and speed-ups that leave play alone keep it. OpenBench rejects a build whose
bench differs from the one given for the test.

Because the bench searches to a fixed depth on one thread, it cannot see how the engine spends
its clock or how its threads work together. Changes to `TimeManager`, `TimeManagerConstants`,
`Search.cpp`/`Search.hpp` or `CommandGo.cpp` can change play while the bench stays the same, so
they always need SPRTs. `scripts/check_bench.py` lists these files, and CI asks for SPRT results
whenever a pull request touches one.

Current bench: **8267248**.

## Keeping the account safe

- The password is stored only in `~/.config/volatile/openbench.conf`, which `setup` makes
  readable by you alone, and in OpenBench's database as a salted hash (`db.sqlite3`, also made
  private). It never appears on a command line: the worker receives it through its environment.
- The server listens on `127.0.0.1`, so only your own machine can reach it. Opening it to other
  machines (`server 0.0.0.0:8000`) prints a warning: OpenBench runs in debug mode with a public
  secret key, and logins travel unencrypted over HTTP. Do that only on a network you trust.
- Use a password you use nowhere else. To change it, run
  `cd ../OpenBench && venv/bin/python3 manage.py changepassword <user>`, then `setup` again.
- Nothing about the account is stored in this repository or sent to GitHub.
- A GitHub token saved with `token` is asked for without being shown and stored only in
  `../OpenBench/Config/` and `../OpenBench/Client/` (`credentials.volatile` and
  `credentials.volatile-spsa`), readable by you alone; OpenBench's `.gitignore` excludes them.
  It is sent only to GitHub. Give it access to "Public repositories (read-only)" and no
  permissions, so it can read nothing that is not public anyway.

## Troubleshooting

| Message | Cause and fix |
|---|---|
| `Bad Credentials` (in `../OpenBench/logs/worker.log`) | Wrong username or password, or the account is not enabled. Run `setup` again; it reports a wrong password and enables the account. |
| `<branch> could not be found` | The branch is not pushed, or GitHub refused OpenBench's request. OpenBench looks branches up through GitHub's API, which allows 60 requests an hour per internet address without a token; a VPN or other shared address can use them up. `curl -s https://api.github.com/rate_limit` shows what is left. Wait for the reset, turn the VPN off, or save a GitHub token with `token` (free; 5000 requests an hour): create a fine-grained token at GitHub → Settings → Developer settings with access to "Public repositories (read-only)" and no permissions, run `token` and paste it, then `shutdown` and `start`. OpenBench sends tokens only for private engines, so this marks Volatile private in your local OpenBench (not in `docs/openbench/`); a private engine cannot test forks, so `--repo` needs `token --remove` first. |
| Bench mismatch (worker) | The number in the commit message is not what the code produces. Run `./Volatile bench` on that commit and fix the message. |
| `cannot reach the server` | The server did not start; see `../OpenBench/logs/server.log`. |
| `<branch> has no tune/spsa/Makefile` | The branch is older than tuning builds. Rebase it onto `main` and push it; `tune` prints the commands. |
| `apply`: `commit or stash your changes first` | `apply` switches to a new branch. Commit your work, or put it aside with `git stash` and bring it back with `git stash pop`. |
| The test stays at "waiting for the worker" | The worker is not running, or still building. `status` shows whether it runs; `../OpenBench/logs/worker.log` shows what it does. |

A forgotten password: `cd ../OpenBench && venv/bin/python3 manage.py changepassword <user>`,
then `setup` again to save the new one.

## Presets in `docs/openbench/`

`Volatile.json` is the configuration for tests. `Volatile-SPSA.json` is the same engine built
from `tune/spsa/` for tunes (see [How tuning builds work](#how-tuning-builds-work)).

- **Tests:** `Threads=1 Hash=16`, SPRT bounds `[0.00, 5.00]` and the UHO Lichess book, as in
  `tests/RunSPRT.cpp`. `STC` is 10+0.1 and `LTC` 20+1, the two `RunSPRT` stages. Unlike
  `RunSPRT`, games with a lasting 400 cp score or a quiet late draw are adjudicated early.
  `Non-regression` uses `[-5.00, 0.00]` for changes that only need to not lose (refactors that
  change the bench, simplifications).
- **Syzygy:** `OPTIONAL` for both the engines' `SyzygyPath` and fastchess adjudication, so a
  worker with tablebases uses them for both engines and one without plays without them. A fixed
  `N-MAN` value would also send `SyzygyProbeLimit`, which Volatile does not have.
- **Workload size:** 32, OpenBench's default. A worker takes 32 game pairs per thread at a time
  and reports results every 30 seconds, so the size only decides how often a worker switches
  between tests running at the same time.
- **`nps`:** 700000 is the bench speed on the reference machine (12 threads) with every thread
  running a bench at once, which is how workers measure themselves. OpenBench scales each worker's
  time control by the ratio, so a worker half as fast gets twice the time.
- **Build:** workers run `make -j EXE=<name> [CXX=<compiler>]` in the repository root. The
  `Makefile` wraps the CMake Release build (Linux, `g++`, POPCNT; BMI2 when the CPU has it).
  Workers download each tested commit as a zip from GitHub; `.gitattributes` leaves the
  tablebases, books and data out of it, so the download is about 1 MB instead of 1.2 GB.

- **Tunes:** 10+0.1, `Threads=1 Hash=16`, the balanced `8moves_v3.epd` book, 2000 iterations of
  8 game pairs, and the same Syzygy and adjudication settings as tests.

After changing either file, load them into the server with `python3 scripts/openbench.py import`.

## Tuning parameters with SPSA

SPSA finds good values for numeric parameters, such as pruning margins or how much time to
spend per move, by playing many game pairs between slightly different settings and moving each
parameter toward the side that scored better. Like an SPRT, it runs on OpenBench, and a few
commands do everything:

```bash
python3 scripts/openbench.py tune <branch> time     # tune the time-management parameters (or: search)
python3 scripts/openbench.py apply <id>             # once the tune has finished: commit the values
git push -u origin tuned/<id>
python3 scripts/openbench.py sprt tuned/<id>        # check that the tuned values beat main
```

### Step by step

1. **Choose what to tune.** A parameter set is a file in `tune/spsa/`:

   | Set | Parameters |
   |---|---|
   | `time` | Time management: the base time per move and how far it may be extended. The three time caps are only tuned on branches that have them. |
   | `search` | Twelve pruning and reduction margins, and the LMR constants `c1` and `c2`. |

   Add `--dry-run` to see exactly what would be tuned, with start values and ranges, without
   starting anything.

2. **Start the tune** with `python3 scripts/openbench.py tune <branch> <set>`. The branch must be
   pushed. The command reads each parameter's current value from that branch, skips parameters
   the branch does not have, creates the tune, starts the server and a worker, and shows the
   progress:

   ```text
   [tune #5] iteration 412 of 2000 (20.6%), 6592 games
   ```

   A tune plays 2000 iterations of 8 game pairs, 32,000 games at 10+0.1, which takes about 11
   hours on 10 threads. Ctrl+C stops watching but leaves the tune running; `tune-watch <id>`
   picks it up again. `stop <id>` pauses it and `resume <id>` continues it. When it finishes,
   the command prints each parameter's start and tuned value and stops the server and worker.

   | Option | Does |
   |---|---|
   | `--iterations <n>` | Fewer iterations finish sooner but give rougher values. |
   | `--tc <tc>` | Tune at another time control, such as `20.0+1.0`. |
   | `--repo <url>` | Tune a branch on someone else's fork. |
   | `--keep-running` | Leave the server and worker running afterwards. |

3. **Apply the values** with `python3 scripts/openbench.py apply <id>`. It creates the branch
   `tuned/<id>` from the exact commit that was tuned, writes each value into both of the
   parameter's declarations in `include/search/SearchConstants.hpp` or
   `include/search/TimeManagerConstants.hpp`, builds the engine, runs the bench, and commits with
   the bench and your sign-off. Your checkout must have no uncommitted changes, because it
   switches to the new branch. `--branch <name>` picks another branch name, and
   `--unfinished` applies the current values of a tune that is still running.

4. **Test the result.** Push `tuned/<id>` and run `sprt` on it, as for any change. SPSA finds
   values that do well under the conditions it tuned in; only the SPRT shows whether they beat
   `main`. Tuned search parameters change the bench; tuned time parameters do not, but they
   still need the SPRT (see [The bench number](#the-bench-number)). If the SPRT fails, delete the
   branch.

### Writing your own parameter set

Copy one of the files in `tune/spsa/` and pass its name, or the path of any `.txt` file. Each
line is `name, min, max, c_end`:

- **`min`, `max`** are the range SPSA may explore. Keep it around the current value; a range far
  too wide makes the first steps too large. Whole-number parameters may leave the range out and
  use the one the engine declares for its UCI option, but those are often very wide. Decimal
  parameters must give a range.
- **`c_end`**, the final step size, may be left out; it is then 1/20 of the range.
- The start value and the type come from the branch being tuned. Text after `#` is ignored.

Tune 5 to 15 parameters at a time. More parameters need more iterations to settle.

`python3 scripts/openbench.py tune <branch> <set> --dry-run` shows the result, and stops with a
clear message if a line is wrong. A parameter can be tuned once the engine exposes it: it is
declared `inline` in the `SPSA_TUNING` block of its constants header, listed in the `uci`
output in `src/uci/UCIHandler.cpp`, and handled in `src/uci/commands/CommandSetOption.cpp`. The
existing parameters show the pattern.

### How tuning builds work

Tunes use a second engine configuration, `docs/openbench/Volatile-SPSA.json`. It builds the
branch from `tune/spsa/`, whose small `Makefile` runs the normal build with `TUNE=1`, so the
binary exposes the parameters as UCI options; play and the bench are unchanged. No branch has
to be edited for tuning, but the branch needs `tune/spsa/`, so a branch from before this
existed must be rebased onto `main` first; `tune` says so. Tunes use the balanced opening book
`8moves_v3.epd`, not the UHO Lichess book of the SPRT tests. `make TUNE=1` builds the same
tuning binary locally.

## Manual setup

What `setup`, `start` and `sprt` do, for running OpenBench by hand or with workers on other machines.

```bash
git clone https://github.com/AndyGrant/OpenBench && cd OpenBench
python3 -m venv venv && . venv/bin/activate && pip install -r requirements.txt
python3 manage.py migrate             # creates db.sqlite3 and the standard UHO books
python3 manage.py import_engines /path/to/Volatile/docs/openbench
python3 manage.py createsuperuser     # a login for http://127.0.0.1:8000/admin/ only
python3 manage.py runserver 127.0.0.1:8000
```

Register an account at `http://127.0.0.1:8000/register/`. New accounts start disabled: in
`/admin/`, open *Profiles*, open the account, tick `enabled`, `approver` and `superuser`, and save.
The `createsuperuser` login has no OpenBench profile and cannot run workers or create tests.

```bash
cd OpenBench/Client
python3 -m venv venv && . venv/bin/activate && pip install requests psutil py-cpuinfo
read -rs OPENBENCH_PASSWORD && export OPENBENCH_PASSWORD   # keeps it out of shell history
python3 client.py -U <user> -S http://127.0.0.1:8000 -T 10 -N 1 -I home \
    --syzygy /path/to/Volatile/syzgy345
```

`-T` is the number of threads for games and `-N` the number of CPU sockets. Leave two threads
free on the machine; games that compete for a core lose time and add noise. For workers on other
machines, start the server on `0.0.0.0:8000` and point `-S` at its address.
