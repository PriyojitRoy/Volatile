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

"""
extract_spsa_params.py
======================
Reads the current tunable parameter values from:
  - include/search/SearchConstants.hpp
  - include/search/TimeManagerConstants.hpp

Then cross-references them against the min/max bounds declared in
spsa_tuner.py and produces an updated `params` block you can paste
directly into spsa_tuner.py so tuning always resumes from the latest
known-good values rather than the stale hardcoded defaults.

Usage:
    python3 scripts/extract_spsa_params.py [--apply]

    --apply   Automatically patch the `params` dict in spsa_tuner.py
              with the current values extracted from the headers.
              Without this flag the script only prints a report.

The script also validates that every current value lies within the
[min, max] range declared in spsa_tuner.py and reports any violations.
"""

import re
import sys
import os
from pathlib import Path

SCRIPT_DIR   = Path(__file__).resolve().parent
PROJECT_ROOT = SCRIPT_DIR.parent

SEARCH_HPP   = PROJECT_ROOT / "include" / "search" / "SearchConstants.hpp"
TIME_HPP     = PROJECT_ROOT / "include" / "search" / "TimeManagerConstants.hpp"
TUNER_PY     = SCRIPT_DIR / "spsa_tuner.py"

def parse_tuner_params(tuner_path: Path) -> dict:
    """
    Parse the `params = { ... }` dict from spsa_tuner.py.
    Returns  {name: {"value": ..., "min": ..., "max": ..., "type": ...}}
    """
    src = tuner_path.read_text()
    # Grab the entire params block between the first { and its matching }
    block_match = re.search(r'params\s*=\s*\{(.+?)\n\s*\}', src, re.DOTALL)
    if not block_match:
        raise RuntimeError("Could not locate `params = { ... }` in spsa_tuner.py")

    block = block_match.group(1)
    params: dict = {}

    for line in block.splitlines():
        # e.g.  "ASPIRATION_BASE": {"value": 50, "min": 10, "max": 100, "type": "int"},
        m = re.match(
            r'\s*"(\w+)"\s*:\s*\{'
            r'.*?"value"\s*:\s*([^,}]+)'
            r'.*?"min"\s*:\s*([^,}]+)'
            r'.*?"max"\s*:\s*([^,}]+)'
            r'.*?"type"\s*:\s*"(\w+)"',
            line
        )
        if m:
            name, raw_val, raw_min, raw_max, typ = (x.strip() for x in m.groups())
            cast = float if typ == "float" else int
            params[name] = {
                "value": cast(raw_val),
                "min":   cast(raw_min),
                "max":   cast(raw_max),
                "type":  typ,
            }

    return params

def parse_hpp_values(hpp_path: Path) -> dict[str, str]:
    """
    Scan a header for lines like:
        inline int    FOO = 123;
        inline double BAR = 1.23;
        constexpr int FOO = 123;   (also captured, as a fallback)
    Returns {name: raw_value_string}.
    Only values inside the SPSA_TUNING block are preferred; if the
    file has no #ifdef at all every match is returned.
    """
    src = hpp_path.read_text()

    # Try to find the #ifdef SPSA_TUNING ... #else block first
    spsa_block_m = re.search(
        r'#ifdef\s+SPSA_TUNING\s*\n(.*?)(?:#else|#endif)',
        src, re.DOTALL
    )
    search_src = spsa_block_m.group(1) if spsa_block_m else src

    pattern = re.compile(
        r'(?:inline|constexpr)\s+(?:int|double|float)\s+(\w+)\s*=\s*([^;]+);'
    )
    return {m.group(1): m.group(2).strip() for m in pattern.finditer(search_src)}

def main():
    apply_patch = "--apply" in sys.argv

    # 1. Parse spsa_tuner.py for bounds + current default values
    print(f"[extract] Reading tuner bounds from: {TUNER_PY}")
    tuner_params = parse_tuner_params(TUNER_PY)
    print(f"[extract] Found {len(tuner_params)} parameters in spsa_tuner.py\n")

    # 2. Parse current values from headers
    print(f"[extract] Reading SearchConstants.hpp ...")
    search_vals = parse_hpp_values(SEARCH_HPP)
    print(f"[extract] Reading TimeManagerConstants.hpp ...")
    time_vals   = parse_hpp_values(TIME_HPP)

    hpp_vals: dict[str, str] = {**search_vals, **time_vals}
    print(f"[extract] Found {len(hpp_vals)} inline constants across both headers\n")

    # 3. Build updated params & validate bounds
    RESET  = "\033[0m"
    RED    = "\033[91m"
    YELLOW = "\033[93m"
    GREEN  = "\033[92m"
    CYAN   = "\033[96m"

    updated_params: dict   = {}
    violations:     list   = []
    not_found:      list   = []
    unchanged:      list   = []
    changed:        list   = []

    for name, meta in tuner_params.items():
        typ      = meta["type"]
        lo, hi   = meta["min"], meta["max"]
        old_val  = meta["value"]
        cast     = float if typ == "float" else int

        if name not in hpp_vals:
            not_found.append(name)
            updated_params[name] = meta.copy()
            continue

        raw      = hpp_vals[name]
        new_val  = cast(raw)

        # Bounds check
        if new_val < lo or new_val > hi:
            violations.append((name, new_val, lo, hi, typ))

        new_meta = {**meta, "value": new_val}
        updated_params[name] = new_meta

        if new_val != old_val:
            changed.append((name, old_val, new_val, typ))
        else:
            unchanged.append(name)


    print("=" * 70)
    print("  PARAMETER EXTRACTION REPORT")
    print("=" * 70)

    if not_found:
        print(f"\n{YELLOW}⚠  Parameters in spsa_tuner.py but NOT found in headers ({len(not_found)}):{RESET}")
        for n in not_found:
            print(f"   • {n}  (keeping existing default)")

    if violations:
        print(f"\n{RED}✗  BOUND VIOLATIONS — current header value is outside [min, max] ({len(violations)}):{RESET}")
        for name, val, lo, hi, typ in violations:
            fmt = ".6g" if typ == "float" else "d"
            print(f"   • {name}: current={val:{fmt}}  range=[{lo:{fmt}}, {hi:{fmt}}]")
        print(f"\n   {RED}These values will be CLAMPED to the nearest bound when applied.{RESET}")
    else:
        print(f"\n{GREEN}✓  All current header values are within their declared min/max bounds.{RESET}")

    if changed:
        print(f"\n{CYAN}↺  Values that differ from the tuner defaults ({len(changed)}):{RESET}")
        for name, old, new, typ in changed:
            fmt = ".6g" if typ == "float" else "d"
            print(f"   • {name}: {old:{fmt}}  →  {new:{fmt}}")

    print(f"\n   Unchanged: {len(unchanged)}  |  Changed: {len(changed)}  |  Missing: {len(not_found)}")

    print("\n" + "=" * 70)
    print("  UPDATED params BLOCK  (copy-paste into spsa_tuner.py if not using --apply)")
    print("=" * 70 + "\n")

    lines = ["    params = {"]
    for name, meta in updated_params.items():
        typ  = meta["type"]
        lo   = meta["min"]
        hi   = meta["max"]
        val  = meta["value"]

        # Clamp violations silently in the output
        val = max(lo, min(hi, val))

        if typ == "float":
            val_s = repr(float(val))
            lo_s  = repr(float(lo))
            hi_s  = repr(float(hi))
        else:
            val_s = str(int(val))
            lo_s  = str(int(lo))
            hi_s  = str(int(hi))

        lines.append(
            f'        "{name}": {{"value": {val_s}, "min": {lo_s}, "max": {hi_s}, "type": "{typ}"}},'
        )
    lines.append("    }")
    block_str = "\n".join(lines)
    print(block_str)

    if apply_patch:
        print("\n" + "=" * 70)
        print("  APPLYING PATCH to spsa_tuner.py ...")
        print("=" * 70)

        src = TUNER_PY.read_text()

        # Match the entire params = { ... } block (non-greedy, multiline)
        old_block_m = re.search(
            r'([ \t]*params\s*=\s*\{)(.+?)(\n[ \t]*\})',
            src, re.DOTALL
        )
        if not old_block_m:
            print(f"{RED}ERROR: Could not locate the params block to patch.{RESET}")
            sys.exit(1)

        inner_lines = []
        for name, meta in updated_params.items():
            typ  = meta["type"]
            lo   = meta["min"]
            hi   = meta["max"]
            val  = meta["value"]
            val  = max(lo, min(hi, val))   # clamp

            if typ == "float":
                val_s = repr(float(val))
                lo_s  = repr(float(lo))
                hi_s  = repr(float(hi))
            else:
                val_s = str(int(val))
                lo_s  = str(int(lo))
                hi_s  = str(int(hi))

            inner_lines.append(
                f'        "{name}": {{"value": {val_s}, "min": {lo_s}, "max": {hi_s}, "type": "{typ}"}},'
            )

        indent  = old_block_m.group(1)   # e.g. "    params = {"
        new_block = indent + "\n" + "\n".join(inner_lines) + old_block_m.group(3)

        patched = src[:old_block_m.start()] + new_block + src[old_block_m.end():]

        backup = TUNER_PY.with_suffix(".py.bak")
        backup.write_text(src)
        print(f"   Backup saved → {backup}")

        TUNER_PY.write_text(patched)
        print(f"{GREEN}   ✓ spsa_tuner.py patched successfully.{RESET}")
        print(f"   {len(changed)} value(s) updated, {len(unchanged)} unchanged, {len(not_found)} kept as-is.")
    else:
        print(
            "\n[Tip] Run with --apply to automatically patch spsa_tuner.py:\n"
            f"      python3 {Path(__file__).name} --apply\n"
        )

if __name__ == "__main__":
    main()
