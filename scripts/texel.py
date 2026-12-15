#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
#
# MIT License
#
# Copyright (c) 2026 Priyojit Roy
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

"""Texel-tune Volatile's evaluation weights with one command.

    python3 scripts/texel.py check     see whether everything needed is in place
    python3 scripts/texel.py selfplay  generate training positions from Volatile's own games
    python3 scripts/texel.py run       tune, apply, build, bench and commit on texel/<date>

Only the standard library is used. See the Texel section of CONTRIBUTING.md.
"""

import argparse
import concurrent.futures
import datetime
import glob
import os
import re
import shutil
import signal
import subprocess
import sys
import time

REPO_ROOT  = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
TUNE_DIR   = os.path.join(REPO_ROOT, 'tune')
RAW_DIR    = os.path.join(REPO_ROOT, 'uho', 'Texel-tuning')
SELFPLAY_DIR = os.path.join(TUNE_DIR, 'selfplay')
BUILD_DIR  = os.path.join(REPO_ROOT, 'build_tuner')
TUNER      = os.path.join(BUILD_DIR, 'run_texel_tuner')
TEXEL_GIT  = 'https://github.com/GediminasMasaitis/texel-tuner'
# The files a run changes, and the only ones it commits.
RESULT_FILES = ('src/eval/hce/EvaluateConstants.cpp', 'tune/input_params.yml', 'tune/output_params.yml')


def fail(message):
    sys.exit('texel: ' + message)


def step(message):
    print('\n==> ' + message, flush=True)


def run(cmd, quiet=False, **kwargs):
    """Runs a command from the repository root. Quiet commands only show their output if
    they fail."""
    if not quiet:
        return subprocess.run(cmd, cwd=REPO_ROOT, check=True, **kwargs)
    proc = subprocess.run(cmd, cwd=REPO_ROOT, capture_output=True, text=True, **kwargs)
    if proc.returncode:
        fail('"%s" failed:\n%s' % (' '.join(cmd), (proc.stdout + proc.stderr)[-3000:]))
    return proc


def git(*args):
    return subprocess.run(['git', *args], cwd=REPO_ROOT, capture_output=True, text=True).stdout


# ------------------------------------------------------------------- what is needed

def tuner_checkout():
    """The texel-tuner folder that tune/config.h names, relative to tune/."""
    with open(os.path.join(TUNE_DIR, 'config.h')) as fin:
        match = re.search(r'#define\s+TEXEL_TUNER_PATH\s+"([^"]+)"', fin.read())
    if not match:
        fail('tune/config.h has no TEXEL_TUNER_PATH')
    return os.path.normpath(os.path.join(TUNE_DIR, match.group(1)))


def datasets():
    """The training chunks in tune/, in numeric order."""
    files = glob.glob(os.path.join(TUNE_DIR, '*.epd'))
    return sorted(files, key=lambda f: [int(t) if t.isdigit() else t for t in re.split(r'(\d+)', f)])


def selfplay_data():
    return sorted(glob.glob(os.path.join(SELFPLAY_DIR, '*.epd')))


def raw_corpus():
    return sorted(glob.glob(os.path.join(RAW_DIR, '**', '*.epd*'), recursive=True))


def max_epochs():
    with open(os.path.join(TUNE_DIR, 'VolatileEval.h')) as fin:
        match = re.search(r'max_epoch\s*=\s*(\d+)', fin.read())
    return int(match.group(1)) if match else None


def compiler_version():
    cxx = os.environ.get('CXX', 'g++')
    try:
        first = subprocess.run([cxx, '--version'], capture_output=True, text=True).stdout.split('\n')[0]
    except OSError:
        return cxx, None
    found = re.findall(r'(\d+)\.\d+(?:\.\d+)?', first)
    return cxx, int(found[-1]) if found else None


def size_text(paths):
    return '%.0f MB' % (sum(os.path.getsize(p) for p in paths) / 1e6)


def checks():
    """(ok, what, how to fix) for everything a run needs."""
    results = []
    checkout = tuner_checkout()
    results.append((os.path.exists(os.path.join(checkout, 'src', 'tuner.cpp')),
                    'texel-tuner at %s' % checkout,
                    '"run" clones it there, or: git clone %s %s' % (TEXEL_GIT, checkout)))
    cxx, major = compiler_version()
    # GCC 10 and Clang 10 are the first with the C++20 features the tuner uses.
    results.append((major is not None and major >= 10, 'C++20 compiler (%s, version %s)' % (cxx, major),
                    'install g++ 10 or newer, or point CXX at one'))
    for tool in ('cmake', 'make'):
        results.append((shutil.which(tool) is not None, tool, 'install %s' % tool))
    chunks, raw = datasets(), raw_corpus()
    if chunks:
        results.append((True, 'training data: %d files in tune/ (%s)' % (len(chunks), size_text(chunks)), ''))
    else:
        results.append((bool(raw), 'training data: none in tune/; %d source files in uho/Texel-tuning/' % len(raw),
                        'put the Ethereal training positions (Ethereal_10M_part*.epd, quiet-labeled.epd) '
                        'in uho/Texel-tuning/; "run" then builds the chunks'))
    own = selfplay_data()
    results.append((True, 'self-play data: %s' % ('%d files in tune/selfplay/ (%s)' % (len(own), size_text(own))
                                                   if own else 'none yet ("texel.py selfplay" makes it)'), ''))
    return results


# ----------------------------------------------------------------------- commands

def cmd_check(args):
    results = checks()
    for ok, what, fix in results:
        print('%s %s' % ('[ok]     ' if ok else '[missing]', what))
        if not ok:
            print('          fix: ' + fix)
    missing = [what for ok, what, _ in results if not ok and not what.startswith('texel-tuner')]
    print('\nReady: python3 scripts/texel.py run' if not missing else
          '\nFix the missing items above, then run: python3 scripts/texel.py run')
    sys.exit(1 if missing else 0)


def cmd_data(args):
    chunks, raw = datasets(), raw_corpus()
    if chunks and not args.force:
        print('tune/ already has %d training files (%s); --force rebuilds them.' % (len(chunks), size_text(chunks)))
        return
    if not raw:
        fail('no Ethereal training positions in uho/Texel-tuning/ to build the chunks from')
    for path in chunks:
        os.remove(path)
    step('Building the training chunks from %d files in uho/Texel-tuning/' % len(raw))
    run([sys.executable, os.path.join('scripts', 'generate_tuning_data.py')])


def build_engine():
    step('Building the engine (make)')
    run(['make'], quiet=True)
    return os.path.join(REPO_ROOT, 'Volatile')


def stockfish_expectation(stockfish, fens, nodes):
    """White's expected score (0..1) for each FEN from Stockfish's own win/draw/loss model."""
    proc = subprocess.Popen([stockfish], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL, text=True, bufsize=1)

    def send(command):
        proc.stdin.write(command + '\n')
        proc.stdin.flush()

    def read_until(prefix):
        lines = []
        for line in proc.stdout:
            lines.append(line)
            if line.startswith(prefix):
                return lines
        fail('Stockfish exited unexpectedly')

    send('uci')
    read_until('uciok')
    for option in ('Threads value 1', 'Hash value 16', 'UCI_ShowWDL value true'):
        send('setoption name ' + option)
    send('isready')
    read_until('readyok')
    scores = []
    for fen in fens:
        send('ucinewgame')
        send('position fen ' + fen)
        send('go nodes %d' % nodes)
        wdl = None
        for line in read_until('bestmove'):
            if m := re.search(r' wdl (\d+) (\d+) (\d+)', line):
                wdl = [int(x) for x in m.groups()]
        if wdl is None:
            fail('Stockfish gave no "wdl"; it needs to support UCI_ShowWDL (Stockfish 12 or newer)')
        expected = (wdl[0] + wdl[1] / 2) / sum(wdl)
        scores.append(expected if fen.split()[1] == 'w' else 1 - expected)
    send('quit')
    proc.wait()
    return scores


def label_text(value):
    """A result the tuner reads: [1.0], or [0.xxxx] (it only parses values starting with 0.)."""
    return '[1.0]' if round(value, 4) >= 1 else '[%.4f]' % max(0.0, value)


def blend_with_stockfish(path, stockfish, nodes, weight, threads):
    with open(path) as fin:
        lines = [line.rstrip('\n') for line in fin if line.strip()]
    fens = [line[:line.rindex('[')].strip() for line in lines]
    results = [float(line[line.rindex('[') + 1:line.rindex(']')]) for line in lines]
    step('Scoring %d positions with Stockfish (%d nodes each, %d threads)' % (len(fens), nodes, threads))
    chunks = [fens[i::threads] for i in range(threads)]
    with concurrent.futures.ThreadPoolExecutor(threads) as pool:
        parts = list(pool.map(lambda chunk: stockfish_expectation(stockfish, chunk, nodes), chunks))
    expected = [None] * len(fens)
    for i, part in enumerate(parts):
        expected[i::threads] = part
    with open(path, 'w') as fout:
        for fen, result, sf in zip(fens, results, expected):
            fout.write('%s %s\n' % (fen, label_text(weight * result + (1 - weight) * sf)))
    print('Each label is now %.2f x game result + %.2f x Stockfish expected score.' % (weight, 1 - weight))


def cmd_selfplay(args):
    if args.stockfish and not shutil.which(args.stockfish) and not os.path.isfile(args.stockfish):
        fail('no Stockfish at %s' % args.stockfish)
    engine = build_engine()
    os.makedirs(SELFPLAY_DIR, exist_ok=True)
    output = os.path.abspath(args.output or os.path.join(
        SELFPLAY_DIR, 'selfplay_%s.epd' % datetime.datetime.now().strftime('%Y-%m-%d_%H%M%S')))
    if os.path.exists(output):
        fail('%s already exists; choose another --output' % output)
    command = [engine, 'selfplay', 'output=' + output, 'games=%d' % args.games, 'threads=%d' % args.threads,
               'nodes=%d' % args.nodes, 'random=%d' % args.random, 'samples=%d' % args.samples]
    if args.book:
        command.append('book=' + os.path.abspath(args.book))
    step('Playing %d self-play games (Ctrl+C stops; the positions written so far are kept)' % args.games)
    try:
        run(command)
    except KeyboardInterrupt:
        print('\nStopped early.')
    if not os.path.exists(output) or not os.path.getsize(output):
        fail('no positions were written')
    if args.stockfish:
        blend_with_stockfish(output, args.stockfish, args.sf_nodes, args.weight, args.threads)
    with open(output) as fin:
        count = sum(1 for _ in fin)
    print('\n%d positions in %s. Tune on all self-play files with:\n'
          '  python3 scripts/texel.py run --selfplay' % (count, os.path.relpath(output, REPO_ROOT)))


def ensure_ready(args):
    """Fetches what can be fetched, and stops with a clear message on what cannot."""
    checkout = tuner_checkout()
    if not os.path.exists(os.path.join(checkout, 'src', 'tuner.cpp')):
        step('Cloning texel-tuner into %s' % checkout)
        run(['git', 'clone', '-q', TEXEL_GIT, checkout])
    for ok, what, fix in checks():
        if not ok and not ((args.data or args.selfplay) and what.startswith('training data')):
            fail('%s is missing; %s ("texel.py check" lists everything)' % (what, fix))
    if not args.data and not args.selfplay and not datasets():
        cmd_data(argparse.Namespace(force=False))


def tune(data, stop_after):
    """Runs the tuner, shows its progress, and stops it after the epoch limit or on Ctrl+C.
    The tuner saves its values every 100 epochs; it is only ever stopped right after a save,
    so tune/output_params.yml is always complete. Returns the numbers for the commit."""
    proc = subprocess.Popen([TUNER, *data], cwd=REPO_ROOT, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, bufsize=1,
                            start_new_session=True)   # so Ctrl+C reaches this script, not the tuner
    stats = {'K': None, 'initial': None, 'error': None, 'epoch': 0, 'saved_epoch': None}
    stopping, interrupts, started = False, [0], time.time()
    total = stop_after or max_epochs() or 0

    def on_interrupt(signum, frame):
        interrupts[0] += 1
        if interrupts[0] > 1:
            os.killpg(proc.pid, signal.SIGKILL)
            fail('\nstopped; the files were not applied or committed')
        print('\nStopping after the next save (every 100 epochs); Ctrl+C again to abort.', flush=True)
    previous = signal.signal(signal.SIGINT, on_interrupt)

    try:
        for line in proc.stdout:
            line = line.rstrip()
            if m := re.search(r'(?:^|\s)K = ([-0-9.e+]+)', line):
                stats['K'] = float(m.group(1))
            elif m := re.search(r'Initial error = ([-0-9.e+]+)', line):
                stats['initial'] = float(m.group(1))
                print('Initial error %.6f with K %.4f. Tuning...' % (stats['initial'], stats['K'] or 0), flush=True)
            elif m := re.search(r'Epoch (\d+) \(([-0-9.e+]+) eps\), error ([-0-9.e+]+)', line):
                stats['epoch'], eps, stats['error'] = int(m.group(1)), float(m.group(2)), float(m.group(3))
                left = (total - stats['epoch']) / eps if eps > 0 and total else 0
                text = 'epoch %d of %d, error %.6f, %.1f epochs/s, about %d min left' % (
                    stats['epoch'], total, stats['error'], eps, left / 60)
                print('\r' + text.ljust(78) if sys.stdout.isatty() else text, end='' if sys.stdout.isatty() else '\n',
                      flush=True)
            elif 'saved to output_params.yml' in line:
                stats['saved_epoch'] = stats['epoch']
                if stats['epoch'] and (interrupts[0] or (stop_after and stats['epoch'] >= stop_after)):
                    stopping = True
                    os.killpg(proc.pid, signal.SIGTERM)
                    break
            elif line.startswith('Parsed ~'):
                print('\r' + line.ljust(40) if sys.stdout.isatty() else line, end='' if sys.stdout.isatty() else '\n',
                      flush=True)
            elif re.search(r'error|exception|terminate|cannot|failed', line, re.IGNORECASE):
                print('\n' + line, flush=True)
        proc.wait()
    finally:
        signal.signal(signal.SIGINT, previous)
    print()
    if not stopping and proc.returncode not in (0, None):
        fail('the tuner stopped with exit code %d' % proc.returncode)
    if not stats['saved_epoch']:
        fail('the tuner stopped before saving any tuned values')
    stats['minutes'] = (time.time() - started) / 60
    return stats


def unique_branch(name):
    candidate, n = name, 1
    while git('rev-parse', '--verify', '--quiet', 'refs/heads/' + candidate).strip():
        n += 1
        candidate = '%s-%d' % (name, n)
    return candidate


def cmd_run(args):
    if git('status', '--porcelain', '--untracked-files=no').strip():
        fail('commit or stash your changes first: a run commits its result on a new branch')
    if args.selfplay and not selfplay_data():
        fail('no self-play data in tune/selfplay/; make some with: python3 scripts/texel.py selfplay')
    ensure_ready(args)
    data = ([os.path.abspath(p) for p in args.data] if args.data else selfplay_data() if args.selfplay
            else datasets())
    for path in data:
        if not os.path.isfile(path):
            fail('no such data file: %s' % path)

    branch = None
    if not args.no_commit:
        branch = unique_branch(args.branch or 'texel/' + datetime.date.today().isoformat())
        run(['git', 'switch', '-q', '-c', branch])
        print('Working on the new branch %s (from %s).' % (branch, git('rev-parse', '--short', 'HEAD~0').strip()))

    step('Writing the current weights to tune/input_params.yml')
    extracted = run([sys.executable, os.path.join('scripts', 'extract_params.py')], quiet=True).stdout
    params = int((re.findall(r'(\d+) parameters', extracted) or ['0'])[0])

    step('Building the tuner (build_tuner/)')
    run(['cmake', '-S', '.', '-B', BUILD_DIR, '-DCMAKE_BUILD_TYPE=Release', '-DUSE_NNUE=OFF', '-DBUILD_TUNING=ON'],
        quiet=True)
    run(['cmake', '--build', BUILD_DIR, '--target', 'run_texel_tuner', '--parallel', str(os.cpu_count() or 4)],
        quiet=True)

    positions = 0
    for path in data:
        with open(path, 'rb') as fin:
            positions += sum(chunk.count(b'\n') for chunk in iter(lambda: fin.read(1 << 24), b''))
    step('Tuning %d parameters on %d positions from %d files (Ctrl+C stops after the next save)'
         % (params, positions, len(data)))
    stats = tune(data, args.epochs)

    step('Writing the tuned weights into src/eval/hce/EvaluateConstants.cpp')
    run([sys.executable, os.path.join('scripts', 'apply_params.py')], quiet=True)

    engine = build_engine()
    step('Running the bench')
    bench = int(re.findall(r'^(\d+) nodes', run([engine, 'bench'], quiet=True).stdout, re.MULTILINE)[-1])

    summary = ('Fit %d evaluation parameters to %d labelled positions (%d file%s) with texel-tuner: '
               'K %.4f, error %.6f -> %.6f after %d epochs.'
               % (params, positions, len(data), '' if len(data) == 1 else 's', stats['K'] or 0,
                  stats['initial'] or 0, stats['error'] or 0, stats['saved_epoch']))
    if args.no_commit:
        print('\n%s\nBench: %d. The files are updated but not committed (--no-commit).' % (summary, bench))
        return

    lines = ['eval: retune HCE weights with Texel', '']
    words, current = summary.split(), '-'
    for word in words:   # wrap the bullet at 72 columns like the other commit messages
        if len(current) + 1 + len(word) > 72:
            lines.append(current)
            current = ' '
        current += ' ' + word
    lines += [current, '- Regenerate src/eval/hce/EvaluateConstants.cpp from the result.', '',
              'Bench: %d' % bench, '',
              # Written out rather than with "git commit -s", which would join it to the Bench line.
              'Signed-off-by: %s <%s>' % (git('config', 'user.name').strip(), git('config', 'user.email').strip()),
              '']
    run(['git', 'add', *RESULT_FILES], quiet=True)
    run(['git', 'commit', '-q', '-F', '-'], quiet=True, input='\n'.join(lines))
    print('\n%s\n\nCommitted on %s (bench %d, %.0f minutes of tuning). Next, push it and test it:\n'
          '  git push -u origin %s\n  python3 scripts/openbench.py sprt %s'
          % (summary, branch, bench, stats['minutes'], branch, branch))


# --------------------------------------------------------------------------- main

HELP = '''usage: texel.py <command> [options]

Texel-tune Volatile's evaluation: fit all weights of the handcrafted evaluation to labelled
positions, then build, bench and commit the result on a new branch, ready for an SPRT.

commands:
  check                 show whether texel-tuner, a C++20 compiler and the training data are there
  data                  build the training chunks in tune/ from uho/Texel-tuning/
  selfplay              play Volatile against itself and keep labelled quiet positions
  run                   extract, tune, apply, build, bench and commit on texel/<date>

examples:
  python3 scripts/texel.py check
  python3 scripts/texel.py run
  python3 scripts/texel.py run --epochs 3000      stop after 3000 epochs instead of 30000
  python3 scripts/texel.py selfplay --games 100000 --stockfish stockfish
  python3 scripts/texel.py run --selfplay         tune on tune/selfplay/*.epd
  python3 scripts/texel.py run -h                 show the options of one command

A run takes from minutes to hours, depending on the data and the epochs; Ctrl+C stops it
cleanly after the tuner's next save. Then: git push, and python3 scripts/openbench.py sprt.
See the Texel section of CONTRIBUTING.md.
'''


def main():
    parser = argparse.ArgumentParser(prog='texel.py', usage='%(prog)s <command> [options]', add_help=False,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('-h', '--help', action='store_true')
    sub = parser.add_subparsers(dest='command', metavar='<command>')
    raw = argparse.RawDescriptionHelpFormatter

    sub.add_parser('check', prog='texel.py check', formatter_class=raw, description=
                   'Show whether everything a run needs is in place: texel-tuner, a C++20 compiler,\n'
                   'cmake, make and the training data. Exits with 1 if something is missing.')

    p = sub.add_parser('data', prog='texel.py data', formatter_class=raw, description=
                       'Build the training chunks tune/tuning_dataset_*.epd from the Ethereal training\n'
                       'positions in uho/Texel-tuning/. "run" does this by itself when tune/ has none.')
    p.add_argument('--force', action='store_true', help='rebuild the chunks even if tune/ has some')

    p = sub.add_parser('selfplay', prog='texel.py selfplay', formatter_class=raw, description=
                       'Build the engine, let it play itself at a fixed node budget per move, and write\n'
                       'quiet positions (not in check, best move not a capture or promotion) labelled\n'
                       'with the game result to tune/selfplay/selfplay_<date>.epd. Games start from the\n'
                       'initial position plus random moves, or from --book; lopsided openings are\n'
                       'discarded. With --stockfish each label also blends in Stockfish\'s expected score.',
                       epilog='examples:\n'
                              '  python3 scripts/texel.py selfplay --games 2000               a quick try\n'
                              '  python3 scripts/texel.py selfplay --games 100000             about 1M positions\n'
                              '  python3 scripts/texel.py selfplay --games 100000 --stockfish stockfish --weight 0.5')
    cores = max(1, (os.cpu_count() or 2) - 1)
    p.add_argument('--games', type=int, default=10000, metavar='N', help='games to play (default: 10000)')
    p.add_argument('--threads', type=int, default=cores, metavar='N',
                   help='games played at once, and Stockfish processes (default: %d)' % cores)
    p.add_argument('--nodes', type=int, default=5000, metavar='N', help='nodes per move (default: 5000)')
    p.add_argument('--book', metavar='FILE', help='start from this EPD book instead of the initial position')
    p.add_argument('--random', type=int, default=8, metavar='N',
                   help='random moves after the start or book position (default: 8)')
    p.add_argument('--samples', type=int, default=10, metavar='N', help='positions kept per game (default: 10)')
    p.add_argument('--output', metavar='FILE', help='output file (default: tune/selfplay/selfplay_<date>.epd)')
    p.add_argument('--stockfish', metavar='PATH', help='blend in this Stockfish\'s expected score for each position')
    p.add_argument('--sf-nodes', type=int, default=20000, metavar='N', help='Stockfish nodes per position (default: 20000)')
    p.add_argument('--weight', type=float, default=0.5, metavar='W',
                   help='with --stockfish: label = W x game result + (1 - W) x Stockfish (default: 0.5)')

    p = sub.add_parser('run', prog='texel.py run', formatter_class=raw, description=
                       'Tune the evaluation from start to finish:\n'
                       '  1. create the branch texel/<date> from the current commit\n'
                       '  2. write the current weights to tune/input_params.yml\n'
                       '  3. build the tuner and fit the weights to the training data\n'
                       '  4. write the tuned weights into src/eval/hce/EvaluateConstants.cpp\n'
                       '  5. build the engine, run the bench, and commit with the bench and sign-off\n'
                       'Your checkout must have no uncommitted changes. Ctrl+C stops the tuner after its\n'
                       'next save (every 100 epochs) and goes on with the values reached so far.',
                       epilog='examples:\n'
                              '  python3 scripts/texel.py run\n'
                              '  python3 scripts/texel.py run --epochs 3000\n'
                              '  python3 scripts/texel.py run --data tune/tuning_dataset_1.epd --no-commit')
    p.add_argument('--epochs', type=int, metavar='N', help='stop after N epochs (default: all, set in tune/VolatileEval.h)')
    p.add_argument('--data', nargs='+', metavar='FILE', help='tune on these EPD files instead of all of tune/*.epd')
    p.add_argument('--selfplay', action='store_true', help='tune on tune/selfplay/*.epd (from "texel.py selfplay")')
    p.add_argument('--branch', metavar='NAME', help='name of the new branch (default: texel/<date>)')
    p.add_argument('--no-commit', action='store_true', help='update the files on the current branch, without a commit')

    args = parser.parse_args()
    if args.help or not args.command:
        print(HELP, end='')
        sys.exit(0 if args.help else 2)
    {'check': cmd_check, 'data': cmd_data, 'selfplay': cmd_selfplay, 'run': cmd_run}[args.command](args)


if __name__ == '__main__':
    try:
        main()
    except subprocess.CalledProcessError as error:
        fail('command failed with exit code %d' % error.returncode)
    except KeyboardInterrupt:
        print()
