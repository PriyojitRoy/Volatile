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

import sys
import os
import subprocess
import re
import time
import optuna
import random
import math

# ==========================================
# Match Configuration
# ==========================================
NO_OF_GAMES = 100
RESIGN_SCORE = 500      
RESIGN_MOVECOUNT = 14     
DRAW_SCORE = 50          
DRAW_MOVECOUNT = 10        
DRAW_MOVENUMBER = 34     
THREADS = 10 #Change accordingly (minimum of 2 are necessary)
# ==========================================

def main():
    if len(sys.argv) < 5:
        print("Usage: python3 spsa_tuner.py <fastchess|cutechess> <runner_path> <opening_book> <engine_path>")
        sys.exit(1)

    runner_type  = sys.argv[1]
    runner_path  = sys.argv[2]
    opening_book = sys.argv[3]
    engine_path  = sys.argv[4]

    print(f"[Python] Starting Optuna Search Tuner with {runner_type} at {runner_path}")
    print(f"[Python] Threads: {THREADS}")
    print(f"[Python] Engine: {engine_path}")

    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = os.path.dirname(script_dir)
    syzygy_path = os.path.join(project_root, "syzgy345")
    print(f"[Python] Syzygy path resolved: {syzygy_path}")
    print(f"[Python] Tuning mode: Search + Time")

    params = {
        "ASPIRATION_BASE": {"value": 26, "min": 10, "max": 100, "type": "int"},
        "ASPIRATION_DEPTH_MULTIPLIER": {"value": 5, "min": -5, "max": 5, "type": "int"},
        "ASPIRATION_STEP_DIVISOR": {"value": 2, "min": 1, "max": 4, "type": "int"},
        "ASPIRATION_MAX_FAILS": {"value": 4, "min": 0, "max": 6, "type": "int"},
        "ASPIRATION_MAX_DELTA": {"value": 1384, "min": 200, "max": 4000, "type": "int"},
        "IIR_MIN_DEPTH": {"value": 4, "min": 2, "max": 10, "type": "int"},
        "RAZOR_MIN_DEPTH": {"value": 2, "min": 1, "max": 6, "type": "int"},
        "NMP_MIN_DEPTH": {"value": 3, "min": 1, "max": 6, "type": "int"},
        "PROBCUT_MIN_DEPTH": {"value": 3, "min": 1, "max": 10, "type": "int"},
        "SE_MIN_DEPTH": {"value": 7, "min": 1, "max": 12, "type": "int"},
        "SE_TT_DEPTH_MARGIN": {"value": 4, "min": 1, "max": 6, "type": "int"},
        "LMP_MIN_DEPTH": {"value": 6, "min": 1, "max": 6, "type": "int"},
        "LMP_MIN_HISTORY": {"value": 1709, "min": 400, "max": 4000, "type": "int"},
        "LMP_BASE_IMPROVING": {"value": 8, "min": 1, "max": 8, "type": "int"},
        "LMP_BASE_NON_IMPROVING": {"value": 3, "min": 1, "max": 8, "type": "int"},
        "LMP_DEPTH_MULTIPLIER": {"value": 3, "min": 1, "max": 5, "type": "int"},
        "FUTILITY_MIN_DEPTH": {"value": 4, "min": 1, "max": 8, "type": "int"},
        "QS_SEE_THRESHOLD": {"value": 0, "min": -200, "max": 100, "type": "int"},
        "SEE_PRUNING_MAX_DEPTH": {"value": 6, "min": 1, "max": 8, "type": "int"},
        "GREAT_HISTORY_SCORE": {"value": 2280, "min": 800, "max": 8000, "type": "int"},
        "HISTORY_MAX_BONUS": {"value": 12967, "min": 3276, "max": 32768, "type": "int"},
        "HISTORY_BONUS_MULT": {"value": 24, "min": 1, "max": 64, "type": "int"},
        "HISTORY_BONUS_MAX_DEPTH": {"value": 7, "min": 4, "max": 32, "type": "int"},
        "HISTORY_AGE_DIVISOR": {"value": 2, "min": 1, "max": 16, "type": "int"},
        "LMR_MIN_DEPTH_REDUCT": {"value": 2, "min": 1, "max": 4, "type": "int"},
        "LMR_MIN_LEGAL_MOVES": {"value": 2, "min": 1, "max": 8, "type": "int"},
        "LMR_HISTORY_DIVISOR": {"value": 2500, "min": 1584, "max": 15842, "type": "int"},
        "CORR_WEIGHT_PAWN": {"value": 272, "min": 40, "max": 404, "type": "int"},
        "CORR_WEIGHT_NONPAWN": {"value": 126, "min": 28, "max": 282, "type": "int"},
        "CORR_WEIGHT_MINOR": {"value": 195, "min": 36, "max": 360, "type": "int"},
        "CORR_WEIGHT_MAJOR": {"value": 160, "min": 30, "max": 302, "type": "int"},
        "CORR_EVAL_DIVISOR": {"value": 1095, "min": 409, "max": 4096, "type": "int"},
        "CORR_HISTORY_DIVISOR": {"value": 697, "min": 204, "max": 2048, "type": "int"},
        "CORR_CLAMP_LIMIT": {"value": 177, "min": 51, "max": 512, "type": "int"},
        "c1": {"value": 1.169402858335951, "min": 0.15, "max": 1.5, "type": "float"},
        "c2": {"value": 2.7192453278092907, "min": 0.45, "max": 4.5, "type": "float"},
        "RAZOR_BASE_MARGIN": {"value": 500, "min": 82, "max": 1600, "type": "int"},
        "RAZOR_DEPTH_MULTIPLIER": {"value": 300, "min": 50, "max": 600, "type": "int"},
        "RFP_MIN_DEPTH": {"value": 8, "min": 1, "max": 16, "type": "int"},
        "RFP_BASE_MARGIN": {"value": 40, "min": 28, "max": 600, "type": "int"},
        "RFP_DEPTH_MULTIPLIER": {"value": 100, "min": 20, "max": 200, "type": "int"},
        "NMP_BASE_MARGIN": {"value": 121, "min": 42, "max": 800, "type": "int"},
        "NMP_DEPTH_MULTIPLIER": {"value": 10, "min": -5, "max": 15, "type": "int"},
        "NMP_BASE_REDUCTION": {"value": 3, "min": 1, "max": 8, "type": "int"},
        "NMP_DEPTH_DIVISOR": {"value": 6, "min": 1, "max": 8, "type": "int"},
        "NMP_EVAL_DIVISOR": {"value": 200, "min": 50, "max": 800, "type": "int"},
        "NMP_VERIFY_DEPTH": {"value": 12, "min": 6, "max": 20, "type": "int"},
        "PROBCUT_BASE_MARGIN": {"value": 220, "min": 40, "max": 800, "type": "int"},
        "PROBCUT_DEPTH_MULTIPLIER": {"value": 0, "min": -5, "max": 15, "type": "int"},
        "PROBCUT_REDUCTION": {"value": 5, "min": 1, "max": 8, "type": "int"},
        "SE_BASE_MARGIN": {"value": 16, "min": 3, "max": 64, "type": "int"},
        "SE_DEPTH_MULTIPLIER": {"value": 3, "min": -2, "max": 5, "type": "int"},
        "FUTILITY_BASE_MARGIN": {"value": 93, "min": 17, "max": 350, "type": "int"},
        "FUTILITY_DEPTH_MARGIN": {"value": 168, "min": 20, "max": 400, "type": "int"},
        "SEE_PRUNING_MULTIPLIER": {"value": 90, "min": 30, "max": 300, "type": "int"},
        "HISTORY_PRUNING_BASE": {"value": 321, "min": 100, "max": 1000, "type": "int"},
        "HISTORY_PRUNING_MULTIPLIER": {"value": 11, "min": -10, "max": 30, "type": "int"},
        "HISTORY_PRUNING_MAX_DEPTH": {"value": 5, "min": 2, "max": 10, "type": "int"},
        "LMR_PV_REDUCT": {"value": -1, "min": -3, "max": 0, "type": "int"},
        "LMR_NON_IMPROVING_REDUCT": {"value": 2, "min": 0, "max": 3, "type": "int"},
        "LMR_FAIL_HIGH_REDUCT": {"value": 1, "min": 0, "max": 3, "type": "int"},
        "LMR_CUTNODE_REDUCT": {"value": 1, "min": 0, "max": 3, "type": "int"},
        "LMR_KILLER_REDUCT": {"value": -2, "min": -3, "max": 0, "type": "int"},
        "LMR_BAD_CAPTURE_HIST_REDUCT": {"value": 3, "min": 0, "max": 3, "type": "int"},
        "LMR_GOOD_CAPTURE_HIST_REDUCT": {"value": -1, "min": -3, "max": 0, "type": "int"},
        "LMR_BAD_CAPTURE_REDUCT": {"value": 2, "min": 0, "max": 3, "type": "int"},
        "CAPTURE_HISTORY_DIVISOR": {"value": 28, "min": 4, "max": 32, "type": "int"},
        "LMR_FAIL_HIGH_MIN": {"value": 1, "min": 1, "max": 4, "type": "int"},
        "TM_CRISIS_MULT": {"value": 1.2605217331394443, "min": 1.0, "max": 3.0, "type": "float"},
        "TM_STABLE_MOVE_THRESHOLD": {"value": 0.5712627257885541, "min": 0.3, "max": 0.9, "type": "float"},
        "TM_STABLE_EXTENSION": {"value": 1.8733229575045707, "min": 1.0, "max": 2.0, "type": "float"},
        "TM_CLEAR_MOVE_THRESHOLD": {"value": 0.7219700257429054, "min": 0.6, "max": 0.95, "type": "float"},
        "TM_EARLY_EXIT_REDUCTION": {"value": 0.7931825310343931, "min": 0.3, "max": 0.9, "type": "float"},
        "TM_OPT_CONST_A": {"value": 0.0077969623002652165, "min": 0.001, "max": 0.01, "type": "float"},
        "TM_OPT_CONST_B": {"value": 0.0003789245635106649, "min": 0.0001, "max": 0.001, "type": "float"},
        "TM_OPT_MAX": {"value": 0.004984110110896974, "min": 0.002, "max": 0.015, "type": "float"},
        "TM_MAX_CONST_A": {"value": 5.174690732779817, "min": 2.0, "max": 6.0, "type": "float"},
        "TM_MAX_CONST_B": {"value": 4.535698726560244, "min": 1.0, "max": 5.0, "type": "float"},
        "TM_MAX_MIN": {"value": 2.936239643134814, "min": 1.5, "max": 4.5, "type": "float"},
        "TM_PLY_WEIGHT_BASE": {"value": 0.9707724399880263, "min": 0.5, "max": 1.5, "type": "float"},
        "TM_PLY_WEIGHT_MULT": {"value": 0.6100176069207494, "min": 0.1, "max": 1.0, "type": "float"},
        "TM_FALLING_EVAL_SCALE": {"value": 0.0025, "min": 0.0, "max": 0.01, "type": "float"},
        "TM_FALLING_EVAL_MIN": {"value": 0.8, "min": 0.5, "max": 1.0, "type": "float"},
        "TM_FALLING_EVAL_MAX": {"value": 1.6, "min": 1.0, "max": 2.5, "type": "float"},
        "TM_PLY_WEIGHT_PEAK": {"value": 36.64894058454923, "min": 20.0, "max": 60.0, "type": "float"},
    }

    tune_dir = os.path.join(os.path.dirname(script_dir), "tune")
    db_path = os.path.join(tune_dir, "optuna_state.db")
    db_url = f"sqlite:///{db_path}"

    print(f"[Python] Database established at: {db_path}")

    print(f"[Python] Loading master book from {opening_book}...")
    with open(opening_book, "r") as bf:
        master_book_lines = bf.readlines()
    print(f"[Python] Loaded {len(master_book_lines)} opening lines.")

    trial_lines = random.Random(1729).sample(master_book_lines, NO_OF_GAMES)

    def objective(trial):

        trial_book_path = f"trial_book_{os.getpid()}_{trial.number}.epd"
        with open(trial_book_path, "w") as tf:
            tf.writelines(trial_lines)
            
        phases = [
            {"tc": "10+0.1", "adjudicate": False, "min_win_rate": 0.44},
            {"tc": "20+1", "adjudicate": True, "min_win_rate": None}
        ]

        phase_win_rates = []

        base_cmd = [
            runner_path,
            "-engine", f"cmd={engine_path}", "name=Test",
            "-engine", f"cmd={engine_path}", "name=Base",
            "-games", "2", "-repeat",
            "-concurrency", f"{THREADS}",
            "-tb", syzygy_path,
            "-openings", f"file={trial_book_path}", "format=epd", "order=sequential"
        ]

        for name, p in params.items():
            radius = (p["max"] - p["min"]) * 0.10
            if p["type"] == "int":
                radius = max(1, math.ceil(radius))
            low = max(p["min"], p["value"] - radius)
            high = min(p["max"], p["value"] + radius)
            if p["type"] == "int":
                val = trial.suggest_int(name, low, high)
            else:
                val = trial.suggest_float(name, low, high)
            base_cmd.insert(2, f"option.{name}={val}")

        for phase in phases:
            cmd = base_cmd.copy()
            cmd.extend(["-each", f"tc={phase['tc']}", "option.Hash=16", f"option.SyzygyPath={syzygy_path}"])
            cmd.extend(["-rounds", f"{NO_OF_GAMES}"])

            if phase["adjudicate"]:
                cmd.extend([
                    "-resign", f"movecount={RESIGN_MOVECOUNT}", f"score={RESIGN_SCORE}",
                    "-draw", f"movenumber={DRAW_MOVENUMBER}", f"movecount={DRAW_MOVECOUNT}", f"score={DRAW_SCORE}"
                ])

            with subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) as proc:
                out_str = ""
                for line in proc.stdout: # type: ignore
                    out_str += line
                    print(line, end='', flush=True)

                proc.wait()
                if proc.returncode != 0:
                    print(f"\n[Python] Fastchess/Cutechess exited with error {proc.returncode}. Failing trial.")
                    if os.path.exists(trial_book_path):
                        os.remove(trial_book_path)
                    trial.set_user_attr("runner_output", out_str[-4000:])
                    raise RuntimeError(f"Match runner exited with {proc.returncode}")

                wins, losses, draws = 0, 0, 0
                matches = re.findall(r'(?:Score of Test vs Base:|Wins:.*?)\s*(\d+)\s*-\s*(\d+)\s*-\s*(\d+)', out_str)
                if matches:
                    wins = int(matches[-1][0])
                    losses = int(matches[-1][1])
                    draws = int(matches[-1][2])
                else:
                    matches2 = re.findall(r'Wins:\s*(\d+),\s*Losses:\s*(\d+),\s*Draws:\s*(\d+)', out_str)
                    if matches2:
                        wins = int(matches2[-1][0])
                        losses = int(matches2[-1][1])
                        draws = int(matches2[-1][2])

            phase_games = wins + losses + draws
            if phase_games != NO_OF_GAMES * 2:
                if os.path.exists(trial_book_path):
                    os.remove(trial_book_path)
                trial.set_user_attr("runner_output", out_str[-4000:])
                raise RuntimeError(f"Incomplete match result: {phase_games} games")

            phase_wr = (wins + (draws / 2.0)) / phase_games
            phase_win_rates.append(phase_wr)
            trial.set_user_attr(phase["tc"], {"wins": wins, "losses": losses, "draws": draws})
            trial.report(phase_wr, len(phase_win_rates))

            if phase["min_win_rate"] is not None and phase_wr < phase["min_win_rate"]:
                print(f"\n[Python] Phase {phase['tc']} win rate {phase_wr:.4f} < {phase['min_win_rate']:.2f}. Failing trial.")
                if os.path.exists(trial_book_path):
                    os.remove(trial_book_path)
                raise optuna.exceptions.TrialPruned()

        # Cleanup temporary trial book
        if os.path.exists(trial_book_path):
            os.remove(trial_book_path)

        avg_wr = sum(phase_win_rates) / len(phase_win_rates)
        return avg_wr

    sampler = optuna.samplers.TPESampler(multivariate=True)
    study = optuna.create_study(
        study_name="Volatile_search&Tuning",
        storage=db_url,
        load_if_exists=True,
        direction="maximize",
        sampler=sampler
    )

    if len(study.trials) == 0:
        baseline = {k: v["value"] for k, v in params.items()}
        study.enqueue_trial(baseline)

    if len(study.trials) > 0:
        last_trial = study.trials[-1]
        if last_trial.state == optuna.trial.TrialState.FAIL:
            if last_trial.params:
                print(f"[Python] The last trial (Trial {last_trial.number}) was aborted. Re-enqueuing its exact configuration...")
                study.enqueue_trial(last_trial.params)

    try:
        study.optimize(objective, n_trials=100000)
    except KeyboardInterrupt:
        print("\n[Python] Ctrl+C detected! Optuna state is safely preserved in the database.")
        sys.exit(0)

    print("\n[Python] Tuning completed!")
    print("Best Trial:")
    print(study.best_trial)

if __name__ == "__main__":
    main()
