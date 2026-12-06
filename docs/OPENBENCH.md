# Testing Volatile with OpenBench

[OpenBench](https://github.com/AndyGrant/OpenBench) is a server that queues SPRT tests and SPSA
tuning runs and hands them to worker machines. This page covers what Volatile provides for it and
how to run a private instance. The [OpenBench wiki](https://github.com/AndyGrant/OpenBench/wiki)
is the reference for the server itself.

## What the repository provides

| Piece | Purpose |
|---|---|
| `./Volatile bench [depth]` | Searches 26 fixed positions to depth 13 (default), one thread, fresh search per position. The last line is `<nodes> nodes <nps> nps`, which OpenBench reads. |
| `Makefile` | Workers build with `make -j EXE=<name> [CXX=<compiler>]` in the repository root. It wraps the CMake Release build, so `cmake` (3.13+) and `g++` must be installed on every worker. |
| `make TUNE=1` | Builds with `SPSA_TUNING`, which exposes the search and time parameters as UCI options for SPSA. Play is unchanged: the bench is identical with and without it. |
| `docs/openbench/Volatile.json` | The engine's OpenBench configuration, ready to import. |

## The bench number

The node count printed by `bench` is a fingerprint of how the engine searches. Any change that
alters it changes the engine's play; refactors, comments and speed-ups that leave play alone keep
it. OpenBench compares the number each worker gets with the one given for the test, and rejects a
build that disagrees, so every test needs the bench of both branches.

Put it in every commit message, before the sign-off:

```
Bench: 8267248
```

Current bench: **8267248** (depth 13).

## Running a private instance on one machine

The server is a Django site with a SQLite database; the worker is a separate script that builds
engines and plays the games. Both can run on the same machine.

**1. Server**

```bash
git clone https://github.com/AndyGrant/OpenBench
cd OpenBench
python3 -m venv venv && . venv/bin/activate
pip install -r requirements.txt
python3 manage.py migrate             # creates db.sqlite3 and the standard UHO books
python3 manage.py createsuperuser     # an admin login for http://127.0.0.1:8000/admin/
python3 manage.py import_engines /path/to/Volatile/docs/openbench/Volatile.json
python3 manage.py runserver 0.0.0.0:8000
```

`migrate` registers the usual opening books, including `UHO_Lichess_4852_v1.epd`, which the
presets select.

**2. Account.** Register a normal account at `http://127.0.0.1:8000/register/`. New accounts
start disabled. Log in to `/admin/` with the superuser, open *Profiles*, and tick `enabled`,
`approver` and `superuser` on the new account. The superuser from `createsuperuser` is only for
`/admin/`; tests and workers use the registered account.

**3. Worker.** In a second terminal, with `git`, `make`, `g++` and `cmake` installed (the worker
builds fastchess and every engine itself):

```bash
cd OpenBench/Client
python3 -m venv venv && . venv/bin/activate
pip install requests psutil py-cpuinfo
python3 client.py -U <user> -P <password> -S http://127.0.0.1:8000 -T 10 -N 1 -I home
```

`-T` is how many threads the worker may use for games and `-N` the number of CPU sockets. On a
12-thread machine, `-T 10` leaves two threads for the server, fastchess and the desktop, as the
local `run_sprt` does with concurrency 10; games that compete for a core lose time and add noise.

Workers download the source of each tested branch from GitHub, so **a branch must be pushed
before it can be tested**. Use test branches for this; nothing has to go to `main`.

**4. First test.** Follow [Testing a change](#testing-a-change) below. If the worker builds both
branches, their benches match and games start, the setup works.

## Starting and stopping

`createsuperuser`, the account and the two virtual environments are one-time steps. After that,
running OpenBench is two terminals:

```bash
# terminal 1: server
cd OpenBench && . venv/bin/activate && python3 manage.py runserver 0.0.0.0:8000

# terminal 2: worker
cd OpenBench/Client && . venv/bin/activate
python3 client.py -U <user> -P <password> -S http://127.0.0.1:8000 -T 10 -N 1 -I home
```

To shut down, press Ctrl+C in the worker, then in the server. Tests and results are kept in
`db.sqlite3`, and an unfinished test continues when both are started again. Stop the worker
before running local matches such as `run_sprt`, since both want every core.

## Testing a change

1. Commit the change on its own branch, with its bench in the message:

   ```bash
   make && ./Volatile bench | tail -n 1     # the number before "nodes"
   ```

   ```
   Bench: <that number>
   ```

2. Push the branch to GitHub.
3. On the website choose *Create Engine Test*, pick Volatile and the **STC** preset, enter the
   dev branch (your change) and the base branch, and submit. The bench fields can stay empty:
   OpenBench reads the last `Bench:` line of each branch's newest commit. The base branch must
   already have the `bench` command and the `Makefile`. With an approver account the test is
   approved at once and the worker picks it up.
4. If the STC test passes, create the same test with the **LTC** preset. If it fails, the change
   is rejected and there is no LTC test. Submit one test at a time; tests running together share
   the worker's threads and each takes longer.

This is the same order as the local `run_sprt`, which plays 10+0.1 and then 20+1.

## Presets in `Volatile.json`

- **Tests:** `Threads=1 Hash=16`, SPRT bounds `[0.00, 5.00]` at 10+0.1 by default, the same as
  `tests/RunSPRT.cpp`. The `LTC` preset switches to 20+1, matching the long `RunSPRT` stage, and
  `Non-regression` uses `[-5.00, 0.00]` for changes that only need to not lose (refactors that
  change the bench, simplifications).
- **`nps`:** 700000 is the bench speed on the reference machine (12 threads) while every thread
  runs a bench at once, which is how workers measure themselves. OpenBench scales each worker's
  time control by the ratio, so a worker half as fast gets twice the time. Re-measure it if the
  engine's speed changes a lot, and update it on the server.
- **Build:** Linux only (the Makefile uses `nproc` and `env -u`), `g++`, and POPCNT. BMI2 is used
  automatically when the worker's CPU has it.

## SPSA tuning

1. Push a branch where the `Makefile` has `TUNE ?= 1`. OpenBench cannot pass extra `make`
   variables, so the tuning branch carries this one-line change.
2. Get the tunable parameters from that build:

   ```bash
   make TUNE=1 && printf 'uci\nquit\n' | ./Volatile | grep '^option name'
   ```

   `type spin` options are integers (`int` in OpenBench). The LMR constants `c1`, `c2` and the
   `TM_*` time-management factors are floats, listed as `type string` with no range, so choose
   their bounds yourself and enter them as `float`.

3. Enter one line per parameter in the SPSA form, in OpenBench's format
   `name, type, value, min, max, c_end, r_end`. A common start is `c_end` about 1/20 of the
   range and `r_end` 0.002, for example:

   ```
   NMP_BASE_REDUCTION, int, 3, 1, 8, 0.5, 0.002
   c1, float, 1.1585, 0.5, 2.0, 0.08, 0.002
   ```

4. When the run finishes, copy the values into `include/search/SearchConstants.hpp` and
   `include/search/TimeManagerConstants.hpp` on a normal branch, and SPRT the result against the
   untuned engine before merging.
