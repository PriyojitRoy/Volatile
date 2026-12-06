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
import sys
import re
import optuna

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    tune_dir = os.path.join(os.path.dirname(script_dir), "tune")
    db_path = os.path.join(tune_dir, "optuna_state.db")
    db_url = f"sqlite:///{db_path}"

    if not os.path.exists(db_path):
        print(f"[ERROR] Database not found at {db_path}. Run the tuner first.")
        sys.exit(1)

    print("[INFO] Loading Optuna study database...")
    study = optuna.load_study(study_name="Volatile_search&Tuning", storage=db_url)
    
    try:
        best_trial = study.best_trial
    except ValueError:
        print("[ERROR] No completed trials found in the database.")
        sys.exit(1)
        
    print(f"\n[SUCCESS] Best trial found (Trial {best_trial.number})")
    print(f"Win Rate / Score: {best_trial.value:.4f}")
    
    best_params = best_trial.params
    
    headers = [
        os.path.join(os.path.dirname(script_dir), "include", "search", "SearchConstants.hpp"),
        os.path.join(os.path.dirname(script_dir), "include", "search", "TimeManagerConstants.hpp")
    ]
    
    total_updated = 0
    for header_path in headers:
        if not os.path.exists(header_path):
            continue

        with open(header_path, "r") as f:
            content = f.read()

        updated_count = 0
        for name, value in best_params.items():
            pattern = rf'(inline|constexpr)\s+(int|double)\s+{name}\s*=\s*[0-9\.-]+;'
            
            def replacer(match):
                keyword = match.group(1)
                type_str = match.group(2)
                val_str = str(value) if type_str == 'double' else str(int(value))
                return f"{keyword} {type_str} {name} = {val_str};"
                
            new_content, count = re.subn(pattern, replacer, content)
            if count > 0:
                content = new_content
                updated_count += 1
                print(f" -> Updated {name} = {value} in {os.path.basename(header_path)}")

        if updated_count > 0:
            with open(header_path, "w") as f:
                f.write(content)
            total_updated += updated_count

    print(f"\n[SUCCESS] Successfully applied {total_updated} parameters.")

if __name__ == "__main__":
    main()
