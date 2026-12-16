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

"""The token command of scripts/openbench.py: an optional GitHub token for OpenBench.

    python3 scripts/openbench.py token             save a token (asked for, never shown)
    python3 scripts/openbench.py token --remove    delete it again

OpenBench asks GitHub's API for every branch it tests, and its worker downloads the source the
same way. Without a token GitHub allows 60 such requests an hour per IP address; when they run
out, creating a test fails with "<branch> could not be found". OpenBench only sends a token for
engines marked private, so with a token saved this marks Volatile's engines private in your
local OpenBench database; docs/openbench/ stays public, so nobody else needs a token.
"""

import getpass
import json
import os
import sys
import urllib.error
import urllib.request

ob = None  # the openbench module; bind() sets it

# Marks the engines private or public again; "import" resets them to docs/openbench/.
PRIVATE_CODE = r'''
from OpenBench.models import EngineConfig
answer(EngineConfig.objects.filter(name__in=P['names']).update(private=P['private']))
'''


def engine_names():
    return sorted(f[:-len('.json')] for f in os.listdir(ob.ENGINE_DIR) if f.endswith('.json'))


def token_files(conf):
    """Where the server (Config/) and the worker (Client/) look for each engine's token."""
    return [os.path.join(conf['dir'], folder, 'credentials.%s' % name.replace(' ', '').lower())
            for name in engine_names() for folder in ('Config', 'Client')]


def have_token(conf):
    return all(os.path.exists(path) for path in token_files(conf))


def sync(conf):
    """Marks the engines private exactly when a token is saved."""
    ob.db(conf, PRIVATE_CODE, names=engine_names(), private=have_token(conf))


def check_token(token):
    """Asks GitHub how many requests an hour the token allows; this request costs nothing."""
    request = urllib.request.Request('https://api.github.com/rate_limit', headers={
        'Authorization': 'token ' + token, 'Accept': 'application/vnd.github+json'})
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            return json.load(response)['resources']['core']['limit']
    except urllib.error.HTTPError as error:
        ob.fail('GitHub rejected the token (HTTP %d); check that it was copied whole and has not expired'
                % error.code)
    except OSError as error:
        ob.fail('cannot reach GitHub to check the token (%s)' % error)


def cmd_token(args):
    conf = ob.ready_conf(account=False)
    if args.remove:
        for path in token_files(conf):
            if os.path.exists(path):
                os.remove(path)
        sync(conf)
        print('Removed the token; Volatile is public in OpenBench again.')
    else:
        print('Create a fine-grained token at https://github.com/settings/personal-access-tokens/new\n'
              'with repository access "Public repositories (read-only)" and no permissions.')
        token = getpass.getpass('GitHub token (not shown): ').strip()
        if not token:
            ob.fail('no token given')
        limit = check_token(token)
        for path in token_files(conf):
            # Created readable only by you, and kept that way if it already existed.
            fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
            os.fchmod(fd, 0o600)
            with os.fdopen(fd, 'w') as fout:
                fout.write(token + '\n')
        sync(conf)
        print('Saved the token for the server and the worker (%d GitHub requests an hour) and marked\n'
              'Volatile private in your OpenBench. Testing a fork with --repo now needs "token --remove".'
              % limit)
    if ob.find_processes(conf)[1]:
        print('The worker reads tokens when it starts: run "shutdown" and "start" (a running test continues).')


def cmd_import(args):
    conf = ob.ready_conf(account=False)
    ob.manage(conf, 'import_engines', ob.ENGINE_DIR)
    sync(conf)


def bind(module):
    """Connects these commands to openbench.py and returns their handlers. Their options and
    help text are in openbench_cli.py."""
    global ob
    ob = module
    return {'token': cmd_token, 'import': cmd_import}


if __name__ == '__main__':
    sys.exit('This module holds the token and import commands of scripts/openbench.py; '
             'run: python3 scripts/openbench.py token -h')
