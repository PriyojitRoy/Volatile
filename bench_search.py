import subprocess, time

def run_bench(engine, depth=11):
    start = time.time()
    p = subprocess.Popen([f"./{engine}"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
    p.stdin.write(f"position startpos\ngo depth {depth}\n")
    p.stdin.flush()
    for line in p.stdout:
        if "bestmove" in line:
            break
    end = time.time()
    return end - start

print(f"Old Engine Depth 11: {run_bench('build_base/Volatile'):.3f}s")
time.sleep(2)
print(f"New Engine Depth 11: {run_bench('build/Volatile'):.3f}s")
