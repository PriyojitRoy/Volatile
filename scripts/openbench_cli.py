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

"""The command line of scripts/openbench.py: every command, its options, and its help text.
The commands themselves live in openbench.py, openbench_spsa.py and openbench_token.py."""

import argparse
import sys

PROG = 'openbench.py'

HELP = '''usage: openbench.py <command> [options]

Test and tune Volatile on a private OpenBench instance on your own machine.

getting started:
  setup                   install OpenBench and create or check your account (once)

testing changes (SPRT):
  sprt <branch> [base]    STC, then LTC if it passes, against main; prints the results
  test <branch> [base]    create a single test without waiting
  status [id]             list recent tests and tunes, or show one
  watch <id>              wait for a test and print its result
  stop | resume <id>      pause or continue a test or tune
  delete <id>             remove a test or tune

tuning parameters (SPSA):
  tune <branch> <set>     tune the parameters in tune/spsa/<set>.txt; prints the values
  tune-watch <id>         wait for a tune and print its values
  apply <id>              commit the values of a finished tune on the branch tuned/<id>

server and worker:
  start | shutdown        run or stop both in the background (sprt and tune start them)
  server | worker         run one of them in this terminal instead
  import                  reload the engine configurations in docs/openbench/
  token                   save a GitHub token, if GitHub's 60 requests an hour run out

examples:
  python3 scripts/openbench.py setup
  python3 scripts/openbench.py sprt my-branch
  python3 scripts/openbench.py tune my-branch time
  python3 scripts/openbench.py sprt -h        show the options of one command

Settings: ~/.config/volatile/openbench.conf (written by setup). Guide: docs/OPENBENCH.md
'''

# name: (description, examples). The description opens each command's own help.
COMMANDS = {
    'setup': ('Install OpenBench next to this repository (../OpenBench), load the engine\n'
              'configurations, and create your account, enabled and allowed to approve its own\n'
              'tests. Saves the settings to ~/.config/volatile/openbench.conf, readable only by you.\n'
              'Safe to run again: it reuses what exists and checks your password.',
              ['setup']),
    'sprt': ('Run the STC SPRT (10+0.1) of a pushed branch against main and, if it passes, the LTC\n'
             'SPRT (20+1). Starts the server and a worker, shows the progress, prints the results\n'
             'to paste into the commit message and pull request, and stops everything again.\n'
             'Exits with 0 only if both stages passed. Ctrl+C stops watching; the test continues.\n'
             'To pause, run "shutdown" (or "stop <id>"); running the same command again later\n'
             'continues the tests of the same commits where they stopped, instead of new ones.',
             ['sprt my-branch', 'sprt my-branch --ltc-non-regression',
              'sprt my-branch               again after "shutdown": continues where it stopped',
              'sprt my-branch --new         start over with new tests',
              'sprt their-branch --repo https://github.com/someone/Volatile']),
    'test': ('Create a single SPRT test of a pushed branch, without waiting for it. Uses the STC\n'
             'preset unless told otherwise.',
             ['test my-branch', 'test my-branch --ltc --non-regression',
              'test my-branch --dry-run      show the test without creating it']),
    'status': ('List the most recent tests and tunes with their state, or show one in detail.',
               ['status', 'status 7', 'status -n 30']),
    'watch': ('Wait for a test to finish and print its result. Ctrl+C stops watching only.',
              ['watch 7']),
    'stop': ('Pause a test or tune. The games stop until it is resumed.', ['stop 7']),
    'resume': ('Continue a paused test or tune.', ['resume 7']),
    'delete': ('Remove a test or tune, so no worker plays it again.', ['delete 7']),
    'tune': ('SPSA-tune the parameters in a parameter set on a pushed branch. Reads each\n'
             'parameter\'s start value from the branch, skips those it does not have, starts the\n'
             'server and a worker, shows the progress, and prints the start and tuned values.\n'
             'A tune of 2000 iterations takes about 11 hours on 10 threads. Ctrl+C stops\n'
             'watching only. Afterwards, "apply <id>" commits the values.',
             ['tune my-branch time', 'tune my-branch search --dry-run',
              'tune my-branch my-set.txt --iterations 1000']),
    'tune-watch': ('Wait for a tune to finish and print its start and tuned values.', ['tune-watch 5']),
    'apply': ('Commit the values of a finished tune: create the branch tuned/<id> from the exact\n'
              'tuned commit, write each value into both declarations of the parameter, build,\n'
              'run the bench, and commit with the bench and your sign-off. Your checkout must\n'
              'have no uncommitted changes.',
              ['apply 5', 'apply 5 --branch tuned-time-management']),
    'start': ('Start the server and a worker in the background, if they are not running yet.\n'
              'Logs go to ../OpenBench/logs/.', ['start']),
    'shutdown': ('Stop the server and the worker. Unfinished tests continue on the next start.',
                 ['shutdown']),
    'server': ('Run the server in this terminal (Ctrl+C stops it) instead of in the background.',
               ['server', 'server 0.0.0.0:8000      let workers on other machines connect']),
    'worker': ('Run a worker in this terminal (Ctrl+C stops it) instead of in the background.',
               ['worker', 'worker -T 6']),
    'import': ('Reload the engine configurations in docs/openbench/ into the server, after they\n'
               'change.', ['import']),
    'token': ('Save a GitHub token for OpenBench, or remove it. Without one, GitHub answers 60\n'
              'requests an hour per IP address, and creating a test fails with "<branch> could not\n'
              'be found" once they run out; with one, 5000. Use a fine-grained token with access to\n'
              '"Public repositories (read-only)" and no permissions. It is asked for without being\n'
              'shown, checked with GitHub, and saved readable only by you in ../OpenBench/Config\n'
              'and ../OpenBench/Client. OpenBench only sends tokens for private engines, so this\n'
              'marks Volatile private in your local OpenBench; testing a fork with --repo then\n'
              'needs "token --remove".',
              ['token', 'token --remove']),
}


def add_arguments(name, p):
    """The arguments of each command."""
    if name in ('sprt', 'test', 'tune'):
        p.add_argument('branch', help='the pushed branch to %s' % ('tune' if name == 'tune' else 'test'))
    if name in ('sprt', 'test'):
        p.add_argument('base', nargs='?', help='the branch to compare against (default: main)')
    if name in ('sprt', 'test', 'tune'):
        p.add_argument('--repo', metavar='URL',
                       help='GitHub repository of the branch, for forks (default: your "origin" remote)')
    if name == 'sprt':
        p.add_argument('--non-regression', action='store_true',
                       help='use the [-5, 0] bounds in both stages, for changes that only must not lose')
        for stage in ('stc', 'ltc'):
            p.add_argument('--%s-non-regression' % stage, action='store_true',
                           help='use the [-5, 0] bounds in the %s stage only' % stage.upper())
        p.add_argument('--stc', type=int, metavar='ID',
                       help='continue from STC test ID instead of starting a new one')
        p.add_argument('--new', action='store_true',
                       help='start new tests even if an earlier run of the same commits left some')
    if name == 'test':
        p.add_argument('--ltc', action='store_true', help='use the LTC preset (20+1)')
        p.add_argument('--non-regression', action='store_true', help='use the [-5, 0] bounds')
        p.add_argument('--preset', default='STC', help='preset from docs/openbench/Volatile.json (default: STC)')
    if name == 'tune':
        p.add_argument('set', help='a parameter set in tune/spsa/ (time, search) or the path of a .txt file')
        p.add_argument('--iterations', type=int, metavar='N', help='SPSA iterations (default: 2000)')
        p.add_argument('--tc', metavar='TC', help='time control, e.g. 20.0+1.0 (default: 10.0+0.1)')
    if name in ('sprt', 'tune', 'tune-watch'):
        p.add_argument('--keep-running', action='store_true',
                       help='leave the server and worker running afterwards')
    if name in ('test', 'tune'):
        p.add_argument('--dry-run', action='store_true', help='show what would be created, without creating it')
    if name == 'status':
        p.add_argument('id', nargs='?', type=int, help='a test or tune to show')
        p.add_argument('-n', '--count', type=int, default=10, help='how many to list (default: 10)')
    if name in ('watch', 'stop', 'resume', 'delete'):
        p.add_argument('id', type=int, help='the test or tune id, as shown by "status"')
    if name in ('tune-watch', 'apply'):
        p.add_argument('id', type=int, help='the tune id, printed when the tune was created')
    if name == 'apply':
        p.add_argument('--branch', metavar='NAME', help='name of the new branch (default: tuned/<id>)')
        p.add_argument('--unfinished', action='store_true', help='apply the values of a tune still running')
    if name == 'server':
        p.add_argument('address', nargs='?', help='host:port to listen on (default: from the settings file)')
    if name == 'token':
        p.add_argument('--remove', action='store_true', help='delete the saved token and make Volatile public again')
    if name == 'worker':
        p.add_argument('-T', '--threads', help='threads for games (default: from the settings file)')


def parse(argv):
    parser = argparse.ArgumentParser(prog=PROG, usage='%(prog)s <command> [options]', add_help=False)
    parser.add_argument('-h', '--help', action='store_true')
    sub = parser.add_subparsers(dest='command', metavar='<command>')
    for name, (description, examples) in COMMANDS.items():
        p = sub.add_parser(name, prog='%s %s' % (PROG, name), description=description,
                           formatter_class=argparse.RawDescriptionHelpFormatter,
                           epilog='examples:\n' + '\n'.join('  python3 scripts/openbench.py ' + e for e in examples))
        add_arguments(name, p)
    args = parser.parse_args(argv)
    if args.help or not args.command:
        print(HELP, end='')
        sys.exit(0 if args.help else 2)
    return args


if __name__ == '__main__':
    sys.exit('This module holds the command line of scripts/openbench.py; run: python3 scripts/openbench.py -h')
