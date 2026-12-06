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

"""Reads the bench recorded in a commit's history. Shared by openbench.py and check_bench.py."""

import os
import re
import subprocess

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))


def bench_in_history(commit, cwd=REPO_ROOT):
    """The bench recorded for a commit: the last "Bench:" line of the newest commit
    that has one. A merge leaves play unchanged, so a merge commit without the line
    takes the bench of the branch it merged (its second parent)."""
    for _ in range(200):
        info = subprocess.run(['git', 'log', '-1', '--format=%P%x00%B', commit], cwd=cwd,
                              check=True, capture_output=True, text=True).stdout
        parents, message = info.split('\x00', 1)
        benches = re.findall(r'^Bench:\s*([0-9,]+)\s*$', message, re.MULTILINE)
        if benches:
            return int(benches[-1].replace(',', ''))
        parents = parents.split()
        if not parents:
            return None
        commit = parents[1] if len(parents) > 1 else parents[0]
    return None
