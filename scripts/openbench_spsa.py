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

"""SPSA tuning commands for scripts/openbench.py: tune, tune-watch and apply.

    python3 scripts/openbench.py tune <branch> <set>    tune the parameters in tune/spsa/<set>.txt
    python3 scripts/openbench.py apply <id>             commit the tuned values on a new branch

Tunes build the branch from tune/spsa (engine "Volatile-SPSA"), which exposes the search and
time parameters as UCI options, so no branch has to be edited for tuning.
"""

import json
import os
import re
import subprocess
import sys
import time

ob = None  # the openbench module; register() sets it

SPSA_ENGINE    = 'Volatile-SPSA'
CONSTANT_FILES = ('include/search/SearchConstants.hpp', 'include/search/TimeManagerConstants.hpp')
# Games one worker thread plays per hour at 10+0.1, measured on the reference machine; only
# used to estimate how long a tune takes.
GAMES_PER_THREAD_HOUR = 300


def fail(message):
    ob.fail(message)


def git(*args, check=True):
    return subprocess.run(['git', *args], cwd=ob.REPO_ROOT, check=check,
                          capture_output=True, text=True).stdout


def spsa_config():
    with open(os.path.join(ob.REPO_ROOT, 'docs', 'openbench', SPSA_ENGINE + '.json')) as fin:
        return json.load(fin)


# --------------------------------------------------------------------- parameter sets

def has_tuning_build(commit):
    return not subprocess.run(['git', 'cat-file', '-e', commit + ':tune/spsa/Makefile'],
                              cwd=ob.REPO_ROOT, capture_output=True).returncode


def tunables(commit):
    """Every parameter a tuning build of the commit exposes: name -> start value, whether it
    is a decimal, and for whole numbers the range its UCI option declares."""
    params = {}
    for path in CONSTANT_FILES:
        text = git('show', '%s:%s' % (commit, path), check=False)
        for kind, name, value in re.findall(r'^\s*inline\s+(int|double)\s+(\w+)\s*=\s*([-+0-9.eE]+)\s*;',
                                            text, re.MULTILINE):
            params[name] = {'float': kind == 'double', 'value': float(value)}
    uci = git('show', commit + ':src/uci/UCIHandler.cpp')
    for name, low, high in re.findall(r'option name (\w+) type spin default " << \w+ << " min (-?\d+) max (-?\d+)', uci):
        if name in params:
            params[name]['range'] = (float(low), float(high))
    options = set(re.findall(r'option name (\w+) type', uci))
    return {name: p for name, p in params.items() if name in options}


def read_set(name):
    folder = os.path.join(ob.REPO_ROOT, 'tune', 'spsa')
    path = name if name.endswith('.txt') else os.path.join(folder, name + '.txt')
    if not os.path.exists(path):
        sets = sorted(f[:-4] for f in os.listdir(folder) if f.endswith('.txt'))
        fail('no parameter set "%s"; the sets in tune/spsa are: %s' % (name, ', '.join(sets)))
    entries = []
    with open(path) as fin:
        for number, line in enumerate(fin, 1):
            fields = [f.strip() for f in line.split('#', 1)[0].split(',') if f.strip()]
            if not fields:
                continue
            if len(fields) not in (1, 3, 4):
                fail('%s, line %d: write "name", "name, min, max" or "name, min, max, c_end"'
                     % (os.path.basename(path), number))
            try:
                entries.append((fields[0], [float(f) for f in fields[1:]]))
            except ValueError:
                fail('%s, line %d: min, max and c_end must be numbers' % (os.path.basename(path), number))
    return path, entries


def number(value, is_float):
    """A value as it appears in C++ and in OpenBench's input: whole numbers without a decimal
    point, decimals with one, both without a long tail of digits."""
    if not is_float:
        return str(int(round(value)))
    text = '%.6g' % value
    return text if any(c in text for c in '.e') else text + '.0'


def spsa_lines(entries, params, branch):
    """OpenBench's input lines (name, type, start, min, max, c_end, r_end) for the parameters
    of the set that the branch has."""
    lines, skipped = [], []
    for name, numbers in entries:
        param = params.get(name)
        if param is None:
            skipped.append(name)
            continue
        if numbers:
            low, high = numbers[:2]
        elif 'range' in param:
            low, high = param['range']
        else:
            fail('%s is a decimal parameter, so its line needs a range: "%s, min, max"' % (name, name))
        if not low <= param['value'] <= high:
            fail('%s starts at %s on %s, outside its range [%g, %g]'
                 % (name, number(param['value'], param['float']), branch, low, high))
        c_end = numbers[2] if len(numbers) == 3 else (high - low) / 20
        if not param['float']:
            c_end = max(c_end, 0.5)   # OpenBench never steps whole numbers by less than 0.5
        lines.append('%s, %s, %s, %g, %g, %.6g, 0.002' % (
            name, 'float' if param['float'] else 'int', number(param['value'], param['float']),
            low, high, c_end))
    return lines, skipped


# ------------------------------------------------------------------ creating and watching

# OpenBench creates tunes only through its website form. This submits the same form, as the
# account in the settings file, through Django directly, the way scripts/openbench.py
# already reads tests.
TUNE_CODE = r'''
from django.contrib.auth.models import User
from django.contrib.sessions.backends.db import SessionStore
from django.test import RequestFactory
import OpenBench.views   # loads create_workload the way the web server does; a direct import is circular
from OpenBench.workloads.create_workload import create_workload
before = Test.objects.order_by('-id').values_list('id', flat=True).first() or 0
request = RequestFactory().post('/tune/new/', P['data'])
request.user = User.objects.get(username=P['user'])
request.session = SessionStore()
create_workload(request, 'TUNE')
new = Test.objects.filter(id__gt=before, author=P['user'], test_mode='SPSA').order_by('-id').first()
answer({'id': new.id if new else None, 'error': request.session.get('error_message')})
'''

TUNE_INFO_CODE = r'''
t = Test.objects.filter(id=P['id'], test_mode='SPSA').first()
if t is None:
    answer(None)
else:
    r = t.spsa_run
    answer({'id': t.id, 'branch': t.dev.name, 'repo': t.dev_repo, 'sha': t.dev.sha, 'bench': t.dev.bench,
            'tc': t.dev_time_control, 'info': t.info, 'games': t.games, 'finished': t.finished,
            'deleted': t.deleted, 'iterations': r.iterations, 'pairs_per': r.pairs_per,
            'params': [[p.name, p.is_float, p.start, p.value] for p in r.parameters.order_by('index')]})
'''


def tune_info(conf, tune_id):
    info = ob.db(conf, TUNE_INFO_CODE, id=tune_id)
    return info or fail('there is no tune %d' % tune_id)


def values_table(t):
    width = max(len(name) for name, _, _, _ in t['params'])
    return '\n'.join('  %-*s  %12s  ->  %s' % (width, name, number(start, is_float), number(value, is_float))
                     for name, is_float, start, value in t['params'])


def watch(conf, tune_id, args):
    print('Watching tune %d (%s/tune/%d/). Ctrl+C stops watching; the tune keeps running.'
          % (tune_id, conf['server'].rstrip('/'), tune_id))
    last = None
    try:
        while True:
            t = tune_info(conf, tune_id)
            if t['finished'] or t['deleted']:
                break
            done = t['games'] // (2 * t['pairs_per'])
            line = '[tune #%d] iteration %d of %d (%.1f%%), %d games' % (
                tune_id, done, t['iterations'], 100.0 * done / t['iterations'], t['games'])
            if sys.stdout.isatty():
                print('\r' + line.ljust(80), end='', flush=True)
            elif line != last:
                print(line, flush=True)
            last = line
            if not ob.find_processes(conf)[1]:
                print('\nThe worker is not running; start it with "start".', flush=True)
            time.sleep(2 * ob.POLL_SECONDS)
    except KeyboardInterrupt:
        sys.exit('\nStopped watching. Tune %d continues; "tune-watch %d" picks it up again.'
                 % (tune_id, tune_id))

    print('\n' + '=' * 72)
    if t['deleted']:
        print('Tune %d was deleted.' % tune_id)
    else:
        print('Tune %d of %s finished after %d games. Start -> tuned values:\n'
              % (tune_id, t['branch'], t['games']))
        print(values_table(t))
        print('\nCommit them on a new branch with:  python3 scripts/openbench.py apply %d' % tune_id)
    print('=' * 72)
    if not getattr(args, 'keep_running', False):
        ob.cmd_shutdown(args)


def cmd_tune(args):
    conf = ob.load_conf() if args.dry_run else ob.ready_conf()
    engine = spsa_config()
    preset = engine['tune_presets']['default']
    repo = args.repo or ob.origin_repo()
    bench = ob.find_bench(repo, args.branch)   # also leaves the branch in FETCH_HEAD
    if not has_tuning_build('FETCH_HEAD'):
        if args.branch == 'main':
            fail('main has no tune/spsa/Makefile yet, which tuning builds need; merge the pull '
                 'request that adds it first')
        fail('%s has no tune/spsa/Makefile, which tuning builds need; rebase it onto main first:\n'
             '  git switch %s && git rebase origin/main && git push --force-with-lease'
             % (args.branch, args.branch))
    path, entries = read_set(args.set)
    lines, skipped = spsa_lines(entries, tunables('FETCH_HEAD'), args.branch)
    for name in skipped:
        print('Skipping %s: %s does not have it.' % (name, args.branch))
    if not lines:
        fail('%s has none of the parameters in %s' % (args.branch, os.path.basename(path)))

    iterations = args.iterations or int(preset['spsa_iterations'])
    pairs = int(preset['spsa_pairs_per'])
    games = 2 * pairs * iterations
    tc = args.tc or preset['both_time_control']
    hours = games / (int(conf['threads']) * GAMES_PER_THREAD_HOUR)
    print('SPSA tune of %s (bench %d): %d parameters from %s, %s, book %s' % (
        args.branch, bench, len(lines), os.path.basename(path), tc, preset['book_name']))
    print('%d iterations x %d game pairs = %d games, about %.0f hours on %s threads at 10+0.1.\n'
          % (iterations, pairs, games, hours, conf['threads']))
    print('\n'.join('  ' + line for line in lines))
    if args.dry_run:
        return

    data = {
        'dev_engine': SPSA_ENGINE, 'dev_repo': repo, 'dev_branch': args.branch,
        'dev_bench': str(bench), 'dev_network': '', 'dev_options': preset['both_options'],
        'dev_time_control': tc, 'book_name': preset['book_name'], 'upload_pgns': 'FALSE',
        'info': 'Parameter set: %s' % os.path.basename(path), 'priority': '0', 'throughput': '1000',
        'syzygy_wdl': preset.get('syzygy_wdl', 'DISABLED'), 'syzygy_adj': preset.get('syzygy_adj', 'OPTIONAL'),
        'win_adj': preset['win_adj'], 'draw_adj': preset['draw_adj'], 'scale_method': 'DEV',
        'scale_nps': str(engine['nps']), 'isa_regex': '.', 'uarch_regex': '.',
        'spsa_inputs': '\n'.join(lines), 'spsa_reporting_type': 'BATCHED',
        'spsa_distribution_type': 'SINGLE', 'spsa_alpha': '0.602', 'spsa_gamma': '0.101',
        'spsa_A_ratio': '0.1', 'spsa_iterations': str(iterations), 'spsa_pairs_per': str(pairs),
    }
    # The server may have an older copy of the tuning configuration, or none yet.
    subprocess.run([ob.venv_python(conf['dir']), 'manage.py', 'import_engines', ob.ENGINE_DIR],
                   cwd=conf['dir'], check=True, capture_output=True)
    ob.ensure_running(conf)
    result = ob.db(conf, TUNE_CODE, data=data, user=conf['username'])
    if not result['id']:
        fail('the server rejected the tune:\n%s' % (result['error'] or 'no reason given'))
    print('\nCreated tune %d.' % result['id'])
    watch(conf, result['id'], args)


def cmd_tune_watch(args):
    watch(ob.ready_conf(), args.id, args)


# ------------------------------------------------------------------------- applying

def write_values(params):
    """Puts each tuned value into both declarations of the parameter, the inline one for
    tuning builds and the constexpr one for normal builds. Returns (name, old, new)."""
    changes, texts = [], {}
    for path in CONSTANT_FILES:
        with open(os.path.join(ob.REPO_ROOT, path)) as fin:
            texts[path] = fin.read()
    for name, is_float, start, value in params:
        new, found, old = number(value, is_float), 0, None
        pattern = re.compile(r'^(\s*(?:inline|constexpr)\s+(?:int|double)\s+%s\s*=\s*)([-+0-9.eE]+)(\s*;)'
                             % re.escape(name), re.MULTILINE)
        for path, text in texts.items():
            for match in pattern.finditer(text):
                old = old or match.group(2)
                found += 1
            texts[path] = pattern.sub(lambda m: m.group(1) + new + m.group(3), text)
        if not found:
            fail('%s is not declared in %s' % (name, ' or '.join(CONSTANT_FILES)))
        changes.append((name, old, new))
    for path, text in texts.items():
        with open(os.path.join(ob.REPO_ROOT, path), 'w') as fout:
            fout.write(text)
    return changes


def cmd_apply(args):
    conf = ob.ready_conf()
    t = tune_info(conf, args.id)
    done = t['games'] // (2 * t['pairs_per'])
    if not t['finished'] and not args.unfinished:
        fail('tune %d is at iteration %d of %d; wait for it, or use --unfinished to apply its '
             'current values' % (args.id, done, t['iterations']))
    if git('status', '--porcelain', '--untracked-files=no').strip():
        fail('commit or stash your changes first: apply creates and switches to a new branch')
    branch = args.branch or 'tuned/%d' % args.id
    if git('rev-parse', '--verify', '--quiet', 'refs/heads/' + branch, check=False).strip():
        fail('branch %s already exists; choose another with --branch' % branch)

    # Start from the exact commit that was tuned.
    subprocess.run(['git', 'fetch', '-q', t['repo'], t['branch']], cwd=ob.REPO_ROOT, check=True)
    if subprocess.run(['git', 'cat-file', '-e', t['sha'] + '^{commit}'], cwd=ob.REPO_ROOT).returncode:
        fail('the tuned commit %s is no longer on %s' % (t['sha'][:8], t['branch']))
    subprocess.run(['git', 'switch', '-q', '-c', branch, t['sha']], cwd=ob.REPO_ROOT, check=True)
    changes = write_values(t['params'])
    print('Created branch %s from %s (%s) with the tuned values. Building and benching...'
          % (branch, t['branch'], t['sha'][:8]))

    build = subprocess.run(['make'], cwd=ob.REPO_ROOT, capture_output=True, text=True)
    if build.returncode:
        fail('the build failed; the values are written but not committed:\n' + build.stdout[-2000:])
    output = subprocess.run([os.path.join(ob.REPO_ROOT, 'Volatile'), 'bench'], check=True,
                            capture_output=True, text=True).stdout
    bench = int(re.findall(r'^(\d+) nodes', output, re.MULTILINE)[-1])

    width = max(len(name) for name, _, _ in changes)
    message = '\n'.join([
        'tune: apply SPSA tune %d (%d parameters)' % (args.id, len(changes)), '',
        '- Values from OpenBench SPSA tune %d of %s at %s, after %d games' % (
            args.id, t['branch'], t['tc'], t['games']),
        '  (%d of %d iterations, %s):' % (done, t['iterations'],
                                          (t['info'] or 'unknown set').replace('Parameter set: ', 'parameter set ')),
        *('  %-*s  %s -> %s' % (width, name, old, new) for name, old, new in changes),
        '', 'Bench: %d' % bench, '',
        # Written out rather than with "git commit -s", which would join it to the Bench line.
        'Signed-off-by: %s <%s>' % (git('config', 'user.name').strip(), git('config', 'user.email').strip()), ''])
    subprocess.run(['git', 'commit', '-q', '-F', '-', *CONSTANT_FILES], cwd=ob.REPO_ROOT,
                   input=message, text=True, check=True)
    print('\n' + message.split('\n\n')[1])
    print('\nCommitted on %s (bench %d). Next, push it and test it against main:\n'
          '  git push -u origin %s\n  python3 scripts/openbench.py sprt %s' % (branch, bench, branch, branch))


# ------------------------------------------------------------------------ registration

def register(sub, module):
    """Adds the tuning commands to openbench.py's parser and returns their handlers."""
    global ob
    ob = module

    p = sub.add_parser('tune', help='SPSA-tune a parameter set on a pushed branch; waits for the values')
    p.add_argument('branch', help='the pushed branch to tune')
    p.add_argument('set', help='a parameter set in tune/spsa (time, search) or a .txt file')
    p.add_argument('--iterations', type=int, help='SPSA iterations (default from Volatile-SPSA.json)')
    p.add_argument('--tc', help='time control, e.g. 20.0+1.0 (default 10.0+0.1)')
    p.add_argument('--repo', help='GitHub repository of the branch (default: your "origin" remote)')
    p.add_argument('--keep-running', action='store_true', help='leave the server and worker running')
    p.add_argument('--dry-run', action='store_true', help='show the tune without creating it')

    p = sub.add_parser('tune-watch', help='wait for a tune and print its values')
    p.add_argument('id', type=int)
    p.add_argument('--keep-running', action='store_true', help='leave the server and worker running')

    p = sub.add_parser('apply', help='commit the values of a finished tune on a new branch')
    p.add_argument('id', type=int)
    p.add_argument('--branch', help='name of the new branch (default tuned/<id>)')
    p.add_argument('--unfinished', action='store_true', help='apply the values of a tune still running')

    return {'tune': cmd_tune, 'tune-watch': cmd_tune_watch, 'apply': cmd_apply}
