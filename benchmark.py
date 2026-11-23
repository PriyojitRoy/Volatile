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
