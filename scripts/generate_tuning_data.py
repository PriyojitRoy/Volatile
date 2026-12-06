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

import os
import glob
import re

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.join(SCRIPT_DIR, '..')

INCLUDE_DIRS = [
    'Texel-tuning',
]

MAX_LINES_PER_FILE = 1000000

def get_clean_fen_and_result(line):
    line = line.strip()
    if not line: return None, None
    
    result = None
    # Check for [0.0], [0.5], [1.0] format
    match_brackets = re.search(r'\[(0\.0|0\.5|1\.0)\]', line)
    if match_brackets:
        result = float(match_brackets.group(1))
    else:
        # Check for "1-0", "0-1", "1/2-1/2" format
        if '"1-0"' in line or ' 1-0' in line:
            result = 1.0
        elif '"0-1"' in line or ' 0-1' in line:
            result = 0.0
        elif '"1/2-1/2"' in line or ' 1/2-1/2' in line:
            result = 0.5
            
    if result is None:
        return None, None
        
    # Clean the FEN (first 4-6 parts)
    # The FEN is strictly the first 4-6 tokens before any operations or scores
    parts = line.split()
    fen_parts = []
    for p in parts:
        if ';' in p or '"' in p or p.startswith('c9') or p.startswith('['):
            break
        fen_parts.append(p)
        if len(fen_parts) == 6: # Standard FEN length
            break
            
    fen = " ".join(fen_parts)
    return fen, result

def main():
    all_files = []
    for inc_dir in INCLUDE_DIRS:
        search_path = os.path.join(PROJECT_ROOT, 'uho', inc_dir, '**', '*.epd*')
        found = glob.glob(search_path, recursive=True)
        all_files.extend(found)
        
    print(f"Found {len(all_files)} dataset files.")
    
    out_dir = os.path.join(PROJECT_ROOT, 'tune')
    os.makedirs(out_dir, exist_ok=True)
    
    file_index = 1
    lines_written = 0
    current_file = None
    
    total_processed = 0
    unique_fens = set()
    
    for file in all_files:
        print(f"Processing {os.path.basename(file)}...")
        with open(file, 'r', encoding='utf-8', errors='ignore') as f:
            for line in f:
                fen, result = get_clean_fen_and_result(line)
                if fen and fen not in unique_fens:
                    unique_fens.add(fen)
                    
                    if current_file is None:
                        out_name = os.path.join(out_dir, f"tuning_dataset_{file_index}.epd")
                        current_file = open(out_name, 'w')
                        print(f"Writing to {out_name}...")
                        
                    current_file.write(f"{fen} [{result:.1f}]\n")
                    lines_written += 1
                    total_processed += 1
                    
                    if lines_written >= MAX_LINES_PER_FILE:
                        current_file.close()
                        current_file = None
                        lines_written = 0
                        file_index += 1

    if current_file is not None:
        current_file.close()

    print(f"Done! Processed {total_processed} unique positions into {file_index} files.")

if __name__ == '__main__':
    main()
