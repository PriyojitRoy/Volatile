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

"""Check that the recorded bench matches the engine, and that a pull request which
changes play carries accepted SPRT results. CI runs this on every pull request.

    python3 scripts/check_bench.py --binary build/Volatile [--base <main commit>]

The pull request description is read from the PR_BODY environment variable, and its
labels (comma-separated) from PR_LABELS.
"""

import argparse
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bench_history import REPO_ROOT, bench_in_history  # noqa: E402

SPRT_PASSED = re.compile(r'H1 (?:was )?accepted', re.IGNORECASE)

# The bench searches to a fixed depth on one thread, so it cannot see how the engine
# spends its clock or how search threads work together. Changes to these files can
# alter play while the bench stays the same, so they always need SPRT results.
UNBENCHED_FILES = (
    'include/search/TimeManager.hpp',
    'include/search/TimeManagerConstants.hpp',
    'src/search/TimeManager.cpp',
    'include/search/Search.hpp',            # root search, iterative deepening, Lazy SMP
    'src/search/Search.cpp',
    'src/uci/commands/CommandGo.cpp',       # reads the clock from "go"
)


# A maintainer puts this label on a pull request that touches the files above without
# changing play (a refactor, a rename, a log message). It waives the SPRT for those files
# only: a changed bench always needs SPRT results. Only people with triage or write access
# can label a pull request, so a contributor cannot waive their own SPRT.
NO_FUNCTIONAL_CHANGE = 'no-functional-change'


_TOKEN_OR_WS = re.compile(
    r'R"([^\s()\\]{0,16})\(.*?\)\1"|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*.*?\*/|\s+',
    re.DOTALL,
)


def git(*args):
    return subprocess.run(['git', *args], cwd=REPO_ROOT, check=True,
                          capture_output=True, text=True).stdout


def git_show_optional(rev, path):
    res = subprocess.run(['git', 'show', '%s:%s' % (rev, path)], cwd=REPO_ROOT,
                         capture_output=True, text=True)
    return res.stdout if res.returncode == 0 else None

_INCLUDE_LINE = re.compile(r'^[ \t]*#[ \t]*include\b[^\n]*$', re.MULTILINE)

def strip_comments_and_whitespace(source):
    # Preserve string and char literals verbatim while stripping comments, include
    # lines and surrounding whitespace, so whitespace changes inside literals are detected.
    source = _INCLUDE_LINE.sub('', source)

    def replace(match):
        token = match.group(0)
        if token.startswith(('"', "'", 'R"')):
            return token
        return ''

    return _TOKEN_OR_WS.sub(replace, source)


def has_substantive_change(merge_base, path):
    base_src = git_show_optional(merge_base, path)
    head_src = git_show_optional('HEAD', path)
    if base_src is None or head_src is None:
        return True
    return strip_comments_and_whitespace(base_src) != strip_comments_and_whitespace(head_src)


def engine_bench(binary):
    output = subprocess.run([binary, 'bench'], check=True, capture_output=True, text=True).stdout
    found = re.findall(r'^(\d+) nodes', output, re.MULTILINE)
    if not found:
        sys.exit('Could not read the node count from "%s bench"' % binary)
    return int(found[-1])


def main():
    parser = argparse.ArgumentParser(
        prog='check_bench.py', formatter_class=argparse.RawDescriptionHelpFormatter,
        description='Check that the "Bench:" lines in the commit messages match the engine, and that\n'
                    'a pull request which changes play carries two accepted SPRT results in its\n'
                    'description. A change needs SPRTs when its bench differs from the base, or when\n'
                    'it touches time management or the threaded search, which the bench cannot\n'
                    'measure. CI runs this on every pull request; it exits with 1 on a problem.',
        epilog='The pull request description is read from the PR_BODY environment variable, and its\n'
               'labels (comma-separated) from PR_LABELS. The label "%s" waives the SPRT\n'
               'for time or thread code when the bench is unchanged.\n\n'
               'examples:\n'
               '  python3 scripts/check_bench.py --binary build/Volatile\n'
               '  python3 scripts/check_bench.py --binary build/Volatile --base origin/main\n'
               '  PR_BODY="$(cat description.md)" python3 scripts/check_bench.py --binary ./Volatile --base origin/main'
               % NO_FUNCTIONAL_CHANGE)
    parser.add_argument('--binary', required=True, metavar='ENGINE', help='the engine to bench, built from this commit')
    parser.add_argument('--base', metavar='COMMIT',
                        help='the commit the pull request merges into; without it, only the bench is checked')
    args = parser.parse_args()

    errors = []
    actual = engine_bench(args.binary)
    recorded = bench_in_history('HEAD')
    print('Bench of this code: %d' % actual)
    print('Bench in the commit messages: %s' % recorded)

    if recorded is None:
        errors.append('No commit records a bench. End the commit message with "Bench: %d".' % actual)
    elif recorded != actual:
        errors.append('The commit message says "Bench: %d", but the code gives %d. '
                      'Run ./Volatile bench and correct the message.' % (recorded, actual))

    if args.base:
        missing = [line for line in git('log', '--no-merges', '--format=%h %s', args.base + '..HEAD').splitlines()
                   if not re.search(r'^Bench:\s*[0-9,]+\s*$',
                                    git('log', '-1', '--format=%B', line.split()[0]), re.MULTILINE)]
        if missing:
            errors.append('These commits have no "Bench: <nodes>" line:\n  ' + '\n  '.join(missing))

        base_bench = bench_in_history(args.base)
        print('Bench of the base branch: %s' % base_bench)
        merge_base = git('merge-base', args.base, 'HEAD').strip()
        changed = git('diff', '--name-only', merge_base, 'HEAD').split()
        unbenched = [f for f in changed if f in UNBENCHED_FILES and has_substantive_change(merge_base, f)]

        labels = {label.strip() for label in (os.environ.get('PR_LABELS') or '').split(',') if label.strip()}
        bench_changed = actual != base_bench
        waived = bool(unbenched) and NO_FUNCTIONAL_CHANGE in labels and not bench_changed

        reasons = []
        if bench_changed:
            reasons.append('the bench changed (%s -> %d)' % (base_bench, actual))
            if NO_FUNCTIONAL_CHANGE in labels:
                print('The "%s" label does not apply: the bench changed, so play changed.'
                      % NO_FUNCTIONAL_CHANGE)
        if unbenched and not waived:
            reasons.append('it changes time management or the threaded search, which the bench '
                           'cannot measure (%s)' % ', '.join(unbenched))
        if waived:
            print('It changes time management or the threaded search (%s), but a maintainer labelled it '
                  '"%s".' % (', '.join(unbenched), NO_FUNCTIONAL_CHANGE))

        if reasons:
            # The template's instructions sit in HTML comments and mention the phrase too.
            body = re.sub(r'<!--.*?-->', '', os.environ.get('PR_BODY') or '', flags=re.DOTALL)
            accepted = len(SPRT_PASSED.findall(body))
            print('This needs accepted STC and LTC SPRTs because %s; found %d accepted result(s) '
                  'in the description.' % (' and '.join(reasons), accepted))
            if accepted < 2:
                errors.append('This changes how the engine plays (%s), so the description needs both '
                              'SPRT results with "H1 accepted": the block printed by '
                              '"python3 scripts/openbench.py sprt <branch>", or both final blocks of '
                              'the local run_sprt. Edit the description and this check runs again.'
                              % '; '.join(reasons))
        elif waived:
            print('The bench is unchanged, so with the label this needs no SPRT.')
        else:
            print('The bench is unchanged and no time or thread code changed, so this needs no SPRT.')

    if errors:
        print('\n' + '\n\n'.join('ERROR: ' + e for e in errors))
        sys.exit(1)
    print('All checks passed.')


if __name__ == '__main__':
    main()
