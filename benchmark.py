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

import subprocess
import time
import re

def run_perft(path, depth=6):
    cmd = [path]
    start_time = time.time()
    process = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    
    process.stdin.write("position startpos\n")
    process.stdin.write(f"perft {depth}\n")
    process.stdin.write("quit\n")
    process.stdin.flush()
    
    total_nodes = 0
    while True:
        line = process.stdout.readline()
        if not line: break
        
        m = re.search(r'Nodes:\s*(\d+)', line)
        if m:
            total_nodes = int(m.group(1))
            break
            
    end_time = time.time()
    process.terminate()
    
    elapsed = end_time - start_time
    nps = total_nodes / elapsed if elapsed > 0 else 0
    return total_nodes, elapsed, nps

depth = 6

print("--- DEMONSTRATING CPU THROTTLING ---")
print("Notice how the elapsed time increases on consecutive runs due to CPU turbo burst limits.\n")

print(f"1. Running perft {depth} on NEW Engine (build/Volatile)...")
nodes, t, nps = run_perft("build/Volatile", depth)
print(f"   -> Nodes: {nodes:,} | Time: {t:.2f}s | NPS: {int(nps):,}\n")

print("Sleeping 5 seconds to prevent throttling...")
time.sleep(5)

print(f"2. Running perft {depth} on NEW Engine AGAIN (build/Volatile)...")
nodes, t, nps = run_perft("build/Volatile", depth)
print(f"   -> Nodes: {nodes:,} | Time: {t:.2f}s | NPS: {int(nps):,}\n")

print("Sleeping 5 seconds to prevent throttling...")
time.sleep(5)

print(f"3. Running perft {depth} on OLD Engine (build_base/Volatile)...")
nodes, t, nps = run_perft("build_base/Volatile", depth)
print(f"   -> Nodes: {nodes:,} | Time: {t:.2f}s | NPS: {int(nps):,}\n")
