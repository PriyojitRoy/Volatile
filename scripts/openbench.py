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

"""Test and tune Volatile on a private OpenBench instance with a few commands.

    python3 scripts/openbench.py setup                 once: install OpenBench, create an account
    python3 scripts/openbench.py sprt <branch>         STC, then LTC if it passes; prints the results
    python3 scripts/openbench.py tune <branch> <set>   SPSA tuning, in openbench_spsa.py

Run with --help for the other commands. Settings live in ~/.config/volatile/openbench.conf,
written by `setup`, readable only by you. Only the standard library is used. See docs/OPENBENCH.md.
"""

import argparse
import getpass
import html
import http.cookiejar
import json
import math
import os
import re
import signal
import socket
import subprocess
import sys
import time
import urllib.parse
import urllib.request

import openbench_spsa
from bench_history import bench_in_history

REPO_ROOT   = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
ENGINE_DIR  = os.path.join(REPO_ROOT, 'docs', 'openbench')   # Volatile.json and Volatile-SPSA.json
ENGINE_JSON = os.path.join(ENGINE_DIR, 'Volatile.json')
ENGINE_NAME = 'Volatile'
CONF_PATH   = os.path.join(os.environ.get('XDG_CONFIG_HOME', os.path.expanduser('~/.config')),
                           'volatile', 'openbench.conf')
OPENBENCH_GIT = 'https://github.com/AndyGrant/OpenBench'
POLL_SECONDS  = 30   # Workers report every 30 seconds; polling faster shows nothing new.

DEFAULTS = {
    'dir'     : os.path.abspath(os.path.join(REPO_ROOT, '..', 'OpenBench')),
    'server'  : 'http://127.0.0.1:8000',
    'username': '',
    'password': '',
    # Two threads stay free for the server, fastchess and the desktop; games that
    # compete for a core lose time on the clock and add noise to the result.
    'threads' : str(max(1, (os.cpu_count() or 2) - 2)),
    'syzygy'  : os.path.join(REPO_ROOT, 'syzgy345'),
}


def fail(message):
    sys.exit('openbench: ' + message)


def run(cmd, **kwargs):
    print('$', ' '.join(cmd))
    subprocess.run(cmd, check=True, **kwargs)


# ---------------------------------------------------------------- configuration

def load_conf():
    conf = dict(DEFAULTS)
    if os.path.exists(CONF_PATH):
        if os.stat(CONF_PATH).st_mode & 0o077:
            os.chmod(CONF_PATH, 0o600)
            print('Note: %s was readable by other users; it is now private.' % CONF_PATH)
        with open(CONF_PATH) as fin:
            for line in fin:
                if '=' in line and not line.lstrip().startswith('#'):
                    key, value = line.split('=', 1)
                    conf[key.strip()] = value.strip()
    return conf


def save_conf(conf):
    # The file holds the OpenBench password, so only the owner may read it, also
    # when an older copy of the file or its folder had wider permissions.
    os.makedirs(os.path.dirname(CONF_PATH), mode=0o700, exist_ok=True)
    os.chmod(os.path.dirname(CONF_PATH), 0o700)
    fd = os.open(CONF_PATH, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    os.fchmod(fd, 0o600)
    with os.fdopen(fd, 'w') as fout:
        fout.write('# Volatile OpenBench settings, written by scripts/openbench.py setup\n')
        for key in DEFAULTS:
            fout.write('%s = %s\n' % (key, conf[key]))
    print('Saved settings to', CONF_PATH)


def ready_conf(account=True):
    conf = load_conf()
    if not os.path.exists(os.path.join(conf['dir'], 'manage.py')):
        fail('OpenBench is not installed at %s; run "setup" first' % conf['dir'])
    if account and not (conf['username'] and conf['password']):
        fail('no account in %s; run "setup" first' % CONF_PATH)
    return conf


def venv_python(path):
    return os.path.join(path, 'venv', 'bin', 'python3')


def manage(conf, *args, env=None):
    run([venv_python(conf['dir']), 'manage.py', *args], cwd=conf['dir'], env=env)


# --------------------------------------------------------------- database access

# The script runs on the machine that hosts the server, so it reads and updates
# tests through Django directly. Parameters arrive as JSON in the environment and
# the answer comes back on a line starting with @@.
DB_PRELUDE = r'''
import json, os
from OpenBench.models import Test, LogEvent
P = json.loads(os.environ['OB_PARAMS'])
def row(t):
    return {'id': t.id, 'dev': t.dev.name, 'base': t.base.name, 'dev_bench': t.dev.bench,
            'base_bench': t.base.bench, 'tc': t.dev_time_control, 'bounds': [t.elolower, t.eloupper],
            'wins': t.wins, 'losses': t.losses, 'draws': t.draws,
            'penta': [t.LL, t.LD, t.DD, t.DW, t.WW], 'llr': t.currentllr,
            'llr_bounds': [t.lowerllr, t.upperllr], 'passed': t.passed, 'failed': t.failed,
            'finished': t.finished, 'deleted': t.deleted, 'approved': t.approved, 'error': t.error,
            'tune': t.test_mode == 'SPSA', 'games': t.games}
def answer(value):
    print('@@' + json.dumps(value))
'''


def db(conf, code, **params):
    env = dict(os.environ, OB_PARAMS=json.dumps(params))
    proc = subprocess.run([venv_python(conf['dir']), 'manage.py', 'shell', '-c', DB_PRELUDE + code],
                          cwd=conf['dir'], env=env, capture_output=True, text=True)
    for line in proc.stdout.splitlines():
        if line.startswith('@@'):
            return json.loads(line[2:])
    fail('database query failed:\n' + (proc.stderr.strip() or proc.stdout.strip()))


def get_test(conf, test_id):
    found = db(conf, "t = Test.objects.filter(id=P['id']).first()\nanswer(row(t) if t else None)",
               id=test_id)
    if not found:
        fail('there is no test %d' % test_id)
    return found


# ------------------------------------------------------------------------ setup

# Creates the account, or checks the password of an existing one, and gives it the
# rights a single-person instance needs. Credentials arrive through the environment
# so they never appear on a command line.
ACCOUNT_CODE = r'''
import os, sys
from django.contrib.auth.models import User
from OpenBench.models import Profile
name, password = os.environ['OB_SETUP_USER'], os.environ['OB_SETUP_PASSWORD']
user = User.objects.filter(username=name).first()
if user is None:
    user = User.objects.create_user(name, '', password)
    print('Created account', name)
elif not user.check_password(password):
    sys.exit('Wrong password for existing account %s; reset it with: python3 manage.py changepassword %s' % (name, name))
profile, _ = Profile.objects.get_or_create(user=user)
profile.enabled = profile.approver = profile.superuser = True
profile.save()
print('Account', name, 'is enabled and can approve tests')
'''


def cmd_setup(args):
    conf = load_conf()
    print('OpenBench will be installed in', conf['dir'])

    if not os.path.exists(os.path.join(conf['dir'], 'manage.py')):
        run(['git', 'clone', OPENBENCH_GIT, conf['dir']])

    for path, packages in ((conf['dir'], ['-r', 'requirements.txt']),
                           (os.path.join(conf['dir'], 'Client'), ['requests', 'psutil', 'py-cpuinfo'])):
        if not os.path.exists(venv_python(path)):
            run([sys.executable, '-m', 'venv', 'venv'], cwd=path)
            run([venv_python(path), '-m', 'pip', 'install', '-q', *packages], cwd=path)

    manage(conf, 'migrate')
    manage(conf, 'import_engines', ENGINE_DIR)
    # The database holds the account's password hash.
    os.chmod(os.path.join(conf['dir'], 'db.sqlite3'), 0o600)

    print('\nOpenBench account (letters and digits only). An existing account is reused.')
    username = input('Username [%s]: ' % conf['username']).strip() or conf['username']
    if not username.isalnum():
        fail('usernames may only contain letters and digits')
    password = getpass.getpass('Password: ')
    if not password:
        fail('a password is required')

    env = dict(os.environ, OB_SETUP_USER=username, OB_SETUP_PASSWORD=password)
    manage(conf, 'shell', '-c', ACCOUNT_CODE, env=env)

    conf['username'], conf['password'] = username, password
    save_conf(conf)
    print('\nDone. Test a pushed branch with:  python3 scripts/openbench.py sprt <branch>')


# ------------------------------------------------------------ server and worker

def server_address(conf):
    return urllib.parse.urlparse(conf['server']).netloc or '127.0.0.1:8000'


def worker_command(conf, threads=None):
    cmd = [venv_python(os.path.join(conf['dir'], 'Client')), 'client.py',
           '-T', str(threads or conf['threads']), '-N', '1', '-I', socket.gethostname()]
    if conf['syzygy'] and os.path.isdir(conf['syzygy']):
        cmd += ['--syzygy', conf['syzygy']]
    # client.py reads the credentials from these variables, which keeps the
    # password out of the process list.
    env = dict(os.environ, OPENBENCH_USERNAME=conf['username'], PYTHONUNBUFFERED='1',
               OPENBENCH_PASSWORD=conf['password'], OPENBENCH_SERVER=conf['server'])
    return cmd, env


def find_processes(conf):
    """PIDs of OpenBench servers and workers running from this installation."""
    root   = os.path.realpath(conf['dir'])
    client = os.path.join(root, 'Client')
    server, worker = [], []
    for pid in filter(str.isdigit, os.listdir('/proc')):
        try:
            with open('/proc/%s/cmdline' % pid, 'rb') as fin:
                argv = [a.decode('utf-8', 'replace') for a in fin.read().split(b'\0') if a]
            cwd = os.path.realpath('/proc/%s/cwd' % pid)
        except OSError:
            continue
        if cwd == root and 'manage.py' in argv and 'runserver' in argv:
            server.append(int(pid))
        elif cwd == client and any(a.endswith(('client.py', 'worker.py')) for a in argv):
            worker.append(int(pid))
    return server, worker


def server_up(conf):
    try:
        return bool(urllib.request.urlopen(conf['server'], timeout=5))
    except OSError:
        return False


def spawn(cmd, cwd, log, env=None):
    os.makedirs(os.path.dirname(log), mode=0o700, exist_ok=True)
    with open(log, 'ab') as out:
        # A new session makes it independent of this terminal, and lets
        # "shutdown" stop it together with everything it started.
        subprocess.Popen(cmd, cwd=cwd, env=env, stdout=out, stderr=subprocess.STDOUT,
                         stdin=subprocess.DEVNULL, start_new_session=True)


def ensure_running(conf):
    logs = os.path.join(conf['dir'], 'logs')
    server, worker = find_processes(conf)

    if not server_up(conf):
        if server:
            fail('a server process exists but %s does not answer; run "shutdown"' % conf['server'])
        warn_if_public(server_address(conf))
        spawn([venv_python(conf['dir']), 'manage.py', 'runserver', '--noreload', server_address(conf)],
              conf['dir'], os.path.join(logs, 'server.log'), dict(os.environ, PYTHONUNBUFFERED='1'))
        for _ in range(60):
            time.sleep(0.5)
            if server_up(conf):
                break
        else:
            fail('the server did not start; see %s' % os.path.join(logs, 'server.log'))
        print('Server started at %s (log: logs/server.log)' % conf['server'])

    if not worker:
        cmd, env = worker_command(conf)
        spawn(cmd, os.path.join(conf['dir'], 'Client'), os.path.join(logs, 'worker.log'), env)
        print('Worker started with %s threads (log: %s)' % (cmd[3], os.path.join(logs, 'worker.log')))


def cmd_start(args):
    conf = ready_conf()
    ensure_running(conf)
    print('Running. Website: %s   Stop with: python3 scripts/openbench.py shutdown' % conf['server'])


def cmd_shutdown(args):
    conf = ready_conf(account=False)
    server, worker = find_processes(conf)
    groups = set()
    for pid in worker + server:
        try:
            groups.add(os.getpgid(pid))
        except ProcessLookupError:
            pass
    groups.discard(os.getpgid(0))
    if not groups:
        print('Nothing is running.')
        return
    # SIGINT is what Ctrl+C sends; the worker passes it on to fastchess and the engines.
    for sig, wait in ((signal.SIGINT, 15), (signal.SIGTERM, 5), (signal.SIGKILL, 0)):
        for group in groups:
            try:
                os.killpg(group, sig)
            except ProcessLookupError:
                pass
        for _ in range(wait * 2):
            if not any(pid_alive(p) for p in worker + server):
                break
            time.sleep(0.5)
        if not any(pid_alive(p) for p in worker + server):
            break
    print('Stopped the server and the worker. Unfinished tests continue on the next start.')


def pid_alive(pid):
    try:
        with open('/proc/%d/stat' % pid) as fin:
            return fin.read().rsplit(')', 1)[1].split()[0] != 'Z'   # zombies have exited
    except (OSError, IndexError):
        return False


def warn_if_public(address):
    if address.rsplit(':', 1)[0].strip('[]') not in ('127.0.0.1', 'localhost', '::1'):
        print('WARNING: %s can be reached from other machines. OpenBench runs in debug mode with a\n'
              'public secret key, and logins travel unencrypted over HTTP. Only do this on a\n'
              'network you trust, and never on public Wi-Fi.' % address)


def cmd_server(args):
    conf = ready_conf(account=False)
    address = args.address or server_address(conf)
    warn_if_public(address)
    print('OpenBench at %s  (Ctrl+C to stop; tests are kept)' % conf['server'])
    manage(conf, 'runserver', address)


def cmd_worker(args):
    conf = ready_conf()
    cmd, env = worker_command(conf, args.threads)
    print('Worker with %s threads  (Ctrl+C to stop)' % cmd[3])
    run(cmd, cwd=os.path.join(conf['dir'], 'Client'), env=env)


# ------------------------------------------------------------------- creating tests

def origin_repo():
    """The GitHub repository of the "origin" remote, as https://github.com/<User>/<Repo>."""
    url = subprocess.run(['git', 'remote', 'get-url', 'origin'], cwd=REPO_ROOT,
                         capture_output=True, text=True).stdout.strip()
    return github_repo(url) or fail('the "origin" remote (%s) is not a GitHub repository'
                                    % (url or 'missing'))


def github_repo(url):
    match = re.match(r'^(?:https://github\.com/|git@github\.com:)([\w.-]+)/([\w.-]+?)(?:\.git)?/?$', url)
    return 'https://github.com/%s/%s' % match.groups() if match else None


def find_bench(repo, branch):
    try:
        subprocess.run(['git', 'fetch', '-q', repo, branch], cwd=REPO_ROOT, check=True)
    except subprocess.CalledProcessError:
        fail('could not fetch "%s" from %s; is it pushed?' % (branch, repo))
    bench = bench_in_history('FETCH_HEAD')
    return bench if bench else fail('no "Bench:" line found in the history of %s' % branch)


def test_payload(conf, branch, base, repo, presets_wanted):
    with open(ENGINE_JSON) as fin:
        engine = json.load(fin)
    presets  = engine['test_presets']
    settings = dict(presets['default'])
    for name in presets_wanted:
        if name not in presets:
            fail('unknown preset %s; choose from %s' % (name, ', '.join(presets)))
        settings.update(presets[name])
    base = base or settings.get('base_branch', 'main')

    data = {
        'action': 'CREATE_TEST', 'username': conf['username'], 'password': conf['password'],
        'test_mode': 'SPRT', 'test_max_games': '', 'upload_pgns': 'FALSE', 'priority': '0',
        'throughput': '1000', 'syzygy_wdl': 'DISABLED', 'syzygy_adj': 'OPTIONAL',
        'scale_method': 'BASE', 'scale_nps': str(engine['nps']), 'isa_regex': '.',
        'uarch_regex': '.', 'info': '',
    }
    # The tested branch comes from your own remote, which may be a fork, or from
    # --repo; the base from the main repository.
    for side, side_repo, side_branch in (('dev', repo or origin_repo(), branch),
                                         ('base', engine['source'], base)):
        data.update({side + '_engine': ENGINE_NAME, side + '_repo': side_repo,
                     side + '_branch': side_branch, side + '_network': '',
                     side + '_bench': str(find_bench(side_repo, side_branch))})
    for key, value in settings.items():
        if key == 'base_branch':
            continue
        if key.startswith('both_'):
            data['dev_' + key[5:]] = data['base_' + key[5:]] = str(value)
        else:
            data[key] = str(value)
    return data


def create_test(conf, data):
    """Submits a test and returns its id."""
    newest = lambda: db(conf, "t = Test.objects.filter(author=P['user']).order_by('-id').first()\n"
                              "answer(t.id if t else 0)", user=conf['username'])
    before = newest()

    # The server answers with a redirect: to the index on success, or back to the
    # form with the errors stored in the session, which the followed page shows.
    opener = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))
    try:
        response = opener.open(conf['server'].rstrip('/') + '/scripts/',
                               urllib.parse.urlencode(data).encode(), timeout=120)
    except OSError as error:
        fail('cannot reach the server at %s (%s)' % (conf['server'], error))
    page = response.read().decode('utf-8', 'replace')

    if urllib.parse.urlparse(response.geturl()).path.rstrip('/') != '/index':
        errors = re.findall(r'<pre>(.*?)</pre>', page, re.DOTALL)
        fail('the server rejected the test:\n' + ('\n'.join(html.unescape(e).strip() for e in errors)
                                                    or 'see %s' % response.geturl()))
    test_id = newest()
    if test_id == before:
        fail('the server accepted the test but it cannot be found')
    return test_id


def describe(data, stage):
    return '%s: %s (bench %s) vs %s (bench %s), %s, bounds %s' % (
        stage, data['dev_branch'], data['dev_bench'], data['base_branch'], data['base_bench'],
        data['dev_time_control'], data['test_bounds'])


# ----------------------------------------------------------------- watching tests

def elo_estimate(t):
    """Elo and its 95% error margin from the game-pair (pentanomial) results."""
    counts = t['penta']
    pairs  = sum(counts)
    if not pairs:
        return None
    scores = [0.0, 0.25, 0.5, 0.75, 1.0]
    mean   = sum(c * s for c, s in zip(counts, scores)) / pairs
    var    = sum(c * (s - mean) ** 2 for c, s in zip(counts, scores)) / pairs
    margin = 1.96 * math.sqrt(var / pairs)
    elo    = lambda s: -400 * math.log10(1 / min(max(s, 1e-6), 1 - 1e-6) - 1)
    return elo(mean), (elo(mean + margin) - elo(mean - margin)) / 2


def state(t):
    if t['deleted']:
        return 'deleted'
    if t['finished']:
        return ('finished' if t['tune'] else 'H1 accepted' if t['passed']
                else 'H0 accepted' if t['failed'] else 'stopped')
    if t['error']:
        return 'error (see the test page)'
    return 'running' if t['wins'] + t['losses'] + t['draws'] else 'waiting for the worker'


def progress(t):
    if t['tune']:
        return 'SPSA tune, %d games' % t['games']
    games = t['wins'] + t['losses'] + t['draws']
    text  = 'games %d  W %d  L %d  D %d  LLR %.2f (%.2f, %.2f)' % (
        games, t['wins'], t['losses'], t['draws'], t['llr'], *t['llr_bounds'])
    elo = elo_estimate(t)
    return text + ('  Elo %+.1f +/- %.1f' % elo if elo else '')


def result_block(t, stage):
    """The result in the form commit messages and pull requests use."""
    games = t['wins'] + t['losses'] + t['draws']
    elo   = elo_estimate(t) or (0.0, 0.0)
    return '\n'.join([
        '%s %s, bounds [%.2f, %.2f]: %s' % (stage, t['tc'], *t['bounds'], state(t)),
        'Elo: %.2f +/- %.2f, Games: %d, Wins: %d, Losses: %d, Draws: %d' % (
            *elo, games, t['wins'], t['losses'], t['draws']),
        'Ptnml(0-2): [%s], LLR: %.2f (%.2f, %.2f)' % (
            ', '.join(map(str, t['penta'])), t['llr'], *t['llr_bounds']),
    ])


def wait_for(conf, test_id, stage):
    print('Waiting for test %d (%s/test/%d/). Ctrl+C stops watching; the test keeps running.'
          % (test_id, conf['server'].rstrip('/'), test_id))
    last = None
    try:
        while True:
            t = get_test(conf, test_id)
            if t['finished'] or t['deleted']:
                print()
                return t
            line = '[%s #%d] %s' % (stage, test_id, progress(t))
            if sys.stdout.isatty():
                print('\r' + line.ljust(110), end='', flush=True)
            elif line != last:
                print(line, flush=True)
            last = line
            if not find_processes(conf)[1]:
                print('\nThe worker is not running; start it with "start".', flush=True)
            time.sleep(POLL_SECONDS)
    except KeyboardInterrupt:
        sys.exit('\nStopped watching. Test %d continues; "watch %d" picks it up again.'
                 % (test_id, test_id))


# ----------------------------------------------------------------------- commands

def cmd_test(args):
    conf = load_conf() if args.dry_run else ready_conf()
    presets = ['LTC' if args.ltc else args.preset] + (['Non-regression'] if args.non_regression else [])
    data = test_payload(conf, args.branch, args.base, args.repo, presets)
    print(describe(data, presets[0]))
    if args.dry_run:
        print(json.dumps({k: ('***' if k == 'password' else v) for k, v in data.items()}, indent=2))
        return
    ensure_running(conf)
    test_id = create_test(conf, data)
    print('Created test %d. Follow it with: python3 scripts/openbench.py watch %d' % (test_id, test_id))


def cmd_sprt(args):
    conf = ready_conf()
    nonreg = lambda stage: ['Non-regression'] if args.non_regression or getattr(
        args, stage.lower() + '_non_regression') else []
    stages = [(stage, [stage] + nonreg(stage)) for stage in ('STC', 'LTC')]
    ensure_running(conf)

    results = []
    for stage, presets in stages:
        if stage == 'STC' and args.stc:   # continue from an STC test that already exists
            test_id, found = args.stc, get_test(conf, args.stc)
            if found['dev'] != args.branch or not found['tc'].startswith('10.0+0.1'):
                fail('test %d is %s at %s, not an STC test of %s' % (test_id, found['dev'], found['tc'], args.branch))
            print('STC: continuing test %d' % test_id)
        else:
            data = test_payload(conf, args.branch, args.base, args.repo, presets)
            print(describe(data, stage))
            test_id = create_test(conf, data)
        t = wait_for(conf, test_id, stage)
        results.append((t, stage))
        print(result_block(t, stage), '\n')
        if not t['passed']:
            break

    passed = len(results) == 2 and all(t['passed'] for t, _ in results)
    print('=' * 72)
    print('SPRT passed. Add this to the commit message above its Bench line (git commit --amend,\n'
          'then git push --force-with-lease) and to the pull request description:\n' if passed else
          'SPRT did not pass, so the change should not be merged:\n')
    print('\n\n'.join(result_block(t, stage) for t, stage in results))
    print('\nBench: %s' % results[0][0]['dev_bench'])
    print('=' * 72)
    if not args.keep_running:
        cmd_shutdown(args)
    sys.exit(0 if passed else 1)


def cmd_status(args):
    conf = ready_conf()
    if args.id:
        t = get_test(conf, args.id)
        print('Test %d: %s vs %s, %s - %s' % (t['id'], t['dev'], t['base'], t['tc'], state(t)))
        print(progress(t))
        return
    tests = db(conf, "answer([row(t) for t in Test.objects.filter(deleted=False).order_by('-id')[:P['n']]])",
               n=args.count)
    server, worker = find_processes(conf)
    print('Server %s, worker %s' % ('running' if server_up(conf) else 'stopped',
                                    'running' if worker else 'stopped'))
    if not tests:
        print('No tests yet.')
    for t in tests:
        print('%4d  %-28s vs %-14s %-10s %-22s %s' % (t['id'], t['dev'][:28], t['base'][:14],
                                                      t['tc'], state(t), progress(t)))


# The same changes the buttons on a test's page make.
ACTION_CODE = r'''
t = Test.objects.filter(id=P['id']).first()
if t is not None:
    if P['action'] == 'STOP':    t.finished = True
    if P['action'] == 'RESTART': t.finished = False
    if P['action'] == 'DELETE':  t.deleted = True
    t.save()
    LogEvent.objects.create(author=P['user'], summary=P['action'], log_file='', test_id=t.id)
answer(t is not None)
'''


def test_action(action, verb):
    def command(args):
        conf = ready_conf()
        if not db(conf, ACTION_CODE, id=args.id, action=action, user=conf['username']):
            fail('there is no test %d' % args.id)
        print('Test %d %s.' % (args.id, verb))
    return command


# --------------------------------------------------------------------------- main

def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                     formatter_class=argparse.RawDescriptionHelpFormatter,
                                     epilog='\n'.join(__doc__.split('\n')[1:]))
    sub = parser.add_subparsers(dest='command', required=True)

    def branch_args(p):
        p.add_argument('branch', help='the pushed branch to test')
        p.add_argument('base', nargs='?', help='the branch to compare against (default main)')
        p.add_argument('--repo', help='GitHub repository of the branch, for forks '
                                      '(default: your "origin" remote)')

    sub.add_parser('setup', help='install OpenBench and create or check your account')

    p = sub.add_parser('sprt', help='STC, then LTC if it passes; prints the results')
    branch_args(p)
    p.add_argument('--non-regression', action='store_true',
                   help='use the [-5, 0] bounds in both stages, for changes that only must not lose')
    for stage in ('stc', 'ltc'):
        p.add_argument('--%s-non-regression' % stage, action='store_true',
                       help='use the [-5, 0] bounds in the %s stage only' % stage.upper())
    p.add_argument('--keep-running', action='store_true',
                   help='leave the server and worker running afterwards')
    p.add_argument('--stc', type=int, metavar='ID',
                   help='continue from STC test ID instead of starting one, e.g. after Ctrl+C')

    p = sub.add_parser('test', help='create one SPRT test')
    branch_args(p)
    p.add_argument('--ltc', action='store_true', help='use the LTC preset (20+1)')
    p.add_argument('--non-regression', action='store_true', help='use the [-5, 0] bounds')
    p.add_argument('--preset', default='STC', help='preset from Volatile.json (default STC)')
    p.add_argument('--dry-run', action='store_true', help='print the request without sending it')

    p = sub.add_parser('status', help='list tests, or show one')
    p.add_argument('id', nargs='?', type=int)
    p.add_argument('-n', '--count', type=int, default=10, help='how many tests to list')

    for name, text in (('watch', 'wait for a test to finish'), ('stop', 'pause a test'),
                       ('resume', 'continue a paused test'), ('delete', 'remove a test')):
        sub.add_parser(name, help=text).add_argument('id', type=int)

    sub.add_parser('start', help='run the server and a worker in the background')
    sub.add_parser('shutdown', help='stop the server and the worker')
    p = sub.add_parser('server', help='run the server in this terminal')
    p.add_argument('address', nargs='?', help='host:port; 0.0.0.0:8000 lets other machines connect')
    p = sub.add_parser('worker', help='run a worker in this terminal')
    p.add_argument('-T', '--threads', help='threads for games (default from the settings file)')
    sub.add_parser('import', help='reload the engine configurations in docs/openbench into the server')
    tuning = openbench_spsa.register(sub, sys.modules[__name__])

    args = parser.parse_args()
    commands = {
        'setup': cmd_setup, 'sprt': cmd_sprt, 'test': cmd_test, 'status': cmd_status,
        'watch': lambda args: print(result_block(wait_for(ready_conf(), args.id, 'test'), 'Test %d' % args.id)),
        'stop': test_action('STOP', 'is paused'),
        'resume': test_action('RESTART', 'will continue'), 'delete': test_action('DELETE', 'is deleted'),
        'start': cmd_start, 'shutdown': cmd_shutdown, 'server': cmd_server, 'worker': cmd_worker,
        'import': lambda args: manage(ready_conf(account=False), 'import_engines', ENGINE_DIR),
        **tuning,
    }
    commands[args.command](args)


if __name__ == '__main__':
    try:
        main()
    except subprocess.CalledProcessError as error:
        fail('command failed with exit code %d' % error.returncode)
    except KeyboardInterrupt:
        print()
