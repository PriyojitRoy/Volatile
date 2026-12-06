# Testing Volatile with OpenBench

[OpenBench](https://github.com/AndyGrant/OpenBench) is a server that queues SPRT tests and SPSA
tuning runs and hands them to worker machines. `scripts/openbench.py` runs a private instance on
your own machine with a few commands. The [OpenBench wiki](https://github.com/AndyGrant/OpenBench/wiki)
is the reference for the server itself.

## Quick start

Requirements: Linux, `python3` with `venv`, `git`, `make`, `cmake` and `g++`.

```bash
python3 scripts/openbench.py setup              # once
python3 scripts/openbench.py sprt <branch>      # test a pushed branch against main
```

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
stages passed. Ctrl+C stops watching but leaves the test running; `watch <id>` picks it up again,
and `sprt <branch> --stc <id>` continues the whole run from that STC test, including LTC.

| Command | Does |
|---|---|
| `sprt <branch> [base]` | STC, then LTC, against `main` or `base`. `--non-regression` uses the `[-5, 0]` bounds in both stages, for changes that only must not lose; `--ltc-non-regression` or `--stc-non-regression` uses them in one stage only (see CONTRIBUTING.md, step 6); `--stc <id>` reuses an STC test that already ran or is running instead of starting a new one; `--keep-running` leaves the server and worker on; `--repo <url>` tests a branch on someone else's fork. |
| `status [id]` | Lists recent tests with their state, games and LLR, or shows one test. |
| `watch <id>` | Waits for a test to finish and prints its result. |
| `stop <id>`, `resume <id>`, `delete <id>` | Pause, continue or remove a test. |
| `test <branch> [--ltc]` | Creates a single test without waiting. `--non-regression` uses the `[-5, 0]` bounds; `--dry-run` shows the test without creating it. |
| `start`, `shutdown` | Start or stop the server and worker in the background. Logs go to `../OpenBench/logs/`. |
| `server`, `worker` | Run one of them in the current terminal instead. |
| `import` | Reloads `docs/openbench/Volatile.json` into the server after it changes. |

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
unless it touches time management or the threaded search (see [The bench number](#the-bench-number)).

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

## Troubleshooting

| Message | Cause and fix |
|---|---|
| `Bad Credentials` (in `../OpenBench/logs/worker.log`) | Wrong username or password, or the account is not enabled. Run `setup` again; it reports a wrong password and enables the account. |
| `<branch> could not be found` | The branch is not pushed, or GitHub refused OpenBench's request. OpenBench looks branches up through GitHub's API, which allows 60 requests an hour per internet address without a token; a VPN or other shared address can use them up. `curl -s https://api.github.com/rate_limit` shows what is left. Wait for the reset or turn the VPN off. |
| Bench mismatch (worker) | The number in the commit message is not what the code produces. Run `./Volatile bench` on that commit and fix the message. |
| `cannot reach the server` | The server did not start; see `../OpenBench/logs/server.log`. |
| The test stays at "waiting for the worker" | The worker is not running, or still building. `status` shows whether it runs; `../OpenBench/logs/worker.log` shows what it does. |

A forgotten password: `cd ../OpenBench && venv/bin/python3 manage.py changepassword <user>`,
then `setup` again to save the new one.

## Presets in `docs/openbench/Volatile.json`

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

After changing `Volatile.json`, load it into the server with `python3 scripts/openbench.py import`.

## SPSA tuning

SPSA runs are created on the website (*Create SPSA Tune*).

1. Push a branch where the `Makefile` has `TUNE ?= 1`. OpenBench cannot pass extra `make`
   variables, so the tuning branch carries this one-line change. `make TUNE=1` builds with
   `SPSA_TUNING`, which exposes the search and time parameters as UCI options; play and bench
   are unchanged.
2. Get the tunable parameters from that build:

   ```bash
   make TUNE=1 && printf 'uci\nquit\n' | ./Volatile | grep '^option name'
   ```

   `type spin` options are integers (`int` in OpenBench). The LMR constants `c1`, `c2` and the
   `TM_*` time-management factors are floats, listed as `type string` with no range, so choose
   their bounds yourself and enter them as `float`.

3. Enter one line per parameter in OpenBench's format `name, type, value, min, max, c_end, r_end`.
   A common start is `c_end` about 1/20 of the range and `r_end` 0.002, for example:

   ```
   NMP_BASE_REDUCTION, int, 3, 1, 8, 0.5, 0.002
   c1, float, 1.1585, 0.5, 2.0, 0.08, 0.002
   ```

4. When the run finishes, copy the values into `include/search/SearchConstants.hpp` and
   `include/search/TimeManagerConstants.hpp` on a normal branch, and SPRT the result against the
   untuned engine before merging.

## Manual setup

What `setup`, `start` and `sprt` do, for running OpenBench by hand or with workers on other machines.

```bash
git clone https://github.com/AndyGrant/OpenBench && cd OpenBench
python3 -m venv venv && . venv/bin/activate && pip install -r requirements.txt
python3 manage.py migrate             # creates db.sqlite3 and the standard UHO books
python3 manage.py import_engines /path/to/Volatile/docs/openbench/Volatile.json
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
