import subprocess
import re
import os
import csv
import time
import random
from datetime import datetime

# Configuration
DEVICES = ["9688d142", "RZCXA1RT62E", "ZD222LPWKD"] 
PROMPT_FILE = "prompt_list.txt"
OUTPUT_CSV = "orchestrator_evaluation.csv"

# Load Sets
RAM_SETS = [[5,10,15,20,25,30,35,40,45,50,55,60,65], [6,11,16,21,26,31,36,41,46,51,56,61,66], [7,12,17,22,27,32,37,42,47,52,57,62,67]]
CPU_SETS = [[5,10,15,20,25,30,35,40,45,50,55,60,65], [6,11,16,21,26,31,36,41,46,51,56,61,66], [7,12,17,22,27,32,37,42,47,52,57,62,67]]

def run_evaluation():
    try:
        with open(PROMPT_FILE, 'r', encoding='utf-8') as f:
            # Read each line, strip whitespace, and ignore empty lines
            prompts = [line.strip() for line in f if line.strip()]
    except Exception as e:
        print(f"Failed to read prompts: {e}")
        return

    if not prompts:
        print("No prompts found in file.")
        return

    print(f"\n🚀 Starting Evaluation: {len(prompts)} prompts per configuration.")
    
    file_exists = os.path.isfile(OUTPUT_CSV)
    with open(OUTPUT_CSV, 'a', newline='') as csvfile:
        writer = csv.writer(csvfile)
        if not file_exists:
            writer.writerow(["timestamp", "ram_d1", "ram_d2", "ram_d3", "cpu_d1", "cpu_d2", "cpu_d3", 
                             "prompt_num", "predicted_winner", "actual_winner", "is_correct",
                             "score_d1", "score_d2", "score_d3", "actual_d1", "actual_d2", "actual_d3"])

        c_cpu = [list(s) for s in CPU_SETS]
        c_ram = [list(s) for s in RAM_SETS]

        while all(len(s) >= 3 for s in c_ram):
            s_ram = [random.sample(c_ram[i], 3) for i in range(3)]
            print(f"\n💎 NEW RAM BATCH: D1={s_ram[0]}, D2={s_ram[1]}, D3={s_ram[2]}")

            while all(len(s) >= 3 for s in c_cpu):
                s_cpu = [random.sample(c_cpu[i], 3) for i in range(3)]
                print(f"  ⚙️ NEW CPU BATCH: D1={s_cpu[0]}, D2={s_cpu[1]}, D3={s_cpu[2]}")

                for r_idx in range(3):
                    for c_idx in range(3):
                        rv = [s_ram[0][r_idx], s_ram[1][r_idx], s_ram[2][r_idx]]
                        cv = [s_cpu[0][c_idx], s_cpu[1][c_idx], s_cpu[2][c_idx]]

                        print(f"\n    [CONFIG] Testing: RAM={rv} CPU={cv}")
                        
                        # Apply loads
                        for i in range(3):
                            subprocess.Popen(f"adb -s {DEVICES[i]} shell 'cd /data/local/tmp/cppllama-bundle && ./loadgen {cv[i]} 4 &'", shell=True, stderr=subprocess.DEVNULL)
                            subprocess.Popen(f"adb -s {DEVICES[i]} shell 'cd /data/local/tmp/cppllama-bundle && ./ramload {rv[i]} 4 &'", shell=True, stderr=subprocess.DEVNULL)
                        
                        time.sleep(10) # Stabilization

                        for p_idx, prompt in enumerate(prompts):
                            print(f"    [PROMPT {p_idx+1}] Triggering orchestrator...")
                            
                            # Using Popen to stream stdout in real-time
                            cmd = f"../build_system/build-tools/trigger_orchestrator 0 \"{prompt[:50]}\"" 
                            proc = subprocess.Popen(cmd, shell=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

                            # Storage for parsing
                            current_results = {"scores": {}, "actuals": {}, "winner": ""}
                            validation_node_capture = None

                            # Stream and Parse concurrently
                            while True:
                                line = proc.stdout.readline()
                                if not line and proc.poll() is not None:
                                    break
                                if line:
                                    line_strip = line.strip()
                                    # STREAM OUTPUT TO TERMINAL
                                    print(f"      > {line_strip}")

                                    # 1. FIX: Parse Thompson Scores from the [BIDS] block
                                    # Matches: "Device: Device2 | Latency Score: 66.700"
                                    score_match = re.search(r"Device:\s+(Device\d+)\s+\|\s+Latency Score:\s+([\d.]+)", line_strip)
                                    if score_match:
                                        dev_name = score_match.group(1)
                                        l_score = float(score_match.group(2))
                                        current_results["scores"][dev_name] = l_score

                                    # 2. FIX: Parse Winner from the [INFO] log line
                                    # Matches: "✓ Winner: Device2 (score: 49.833328)"
                                    winner_log_match = re.search(r"✓ Winner:\s+(Device\d+)", line_strip)
                                    if winner_log_match:
                                        current_results["winner"] = winner_log_match.group(1)

                                    # 3. FIX: Also check for the [WINNER] block as a fallback
                                    # Matches: "[WINNER] Device2 (latency score: 66.494s)"
                                    winner_block_match = re.search(r"\[WINNER\]\s+(Device\d+)", line_strip)
                                    if winner_block_match and not current_results["winner"]:
                                        current_results["winner"] = winner_block_match.group(1)

                                    # 4. Parse Validation Results Block
                                    # Matches: "[VALIDATION_RESULT] Node: Device1"
                                    node_header_match = re.search(r"\[VALIDATION_RESULT\] Node:\s+(Device\d+)", line_strip)
                                    if node_header_match:
                                        validation_node_capture = node_header_match.group(1)

                                    # Detect latency within a captured block
                                    # Matches: "Actual Full Latency:     3.362s"
                                    if validation_node_capture:
                                        latency_match = re.search(r"Actual Full Latency:\s+([\d.]+)s", line_strip)
                                        if latency_match:
                                            current_results["actuals"][validation_node_capture] = float(latency_match.group(1))
                                            validation_node_capture = None

                            # WRITE TO CSV AFTER EACH PROMPT
                            if current_results["actuals"]:
                                act = current_results["actuals"]
                                a1 = act.get("Device1", "")
                                a2 = act.get("Device2", "")
                                a3 = act.get("Device3", "")
                                
                                gt_winner = min(act, key=act.get) if act else "N/A"
                                correct = "YES" if current_results["winner"] == gt_winner else "NO"

                                writer.writerow([
                                    datetime.now().strftime("%H:%M:%S"),
                                    rv[0], rv[1], rv[2], cv[0], cv[1], cv[2], p_idx+1,
                                    current_results["winner"], gt_winner, correct,
                                    current_results["scores"].get("Device1", ""), 
                                    current_results["scores"].get("Device2", ""), 
                                    current_results["scores"].get("Device3", ""),
                                    a1, a2, a3
                                ])
                                csvfile.flush() # Force write to file immediately
                                print(f"    [SUCCESS] Logged: Winner={current_results['winner']}, ActualBest={gt_winner}")
                            else:
                                print(f"    [WARNING] No actual latency captured for Prompt {p_idx+1}")

                        # Cleanup loads
                        for i in range(3): subprocess.run(f"adb -s {DEVICES[i]} shell 'pkill loadgen; pkill ramload'", shell=True, stderr=subprocess.DEVNULL)

                # Remove used CPU
                for i in range(3):
                    for v in s_cpu[i]: c_cpu[i].remove(v)

            # Reset CPU and remove RAM
            c_cpu = [list(s) for s in CPU_SETS]
            for i in range(3):
                for v in s_ram[i]: c_ram[i].remove(v)

if __name__ == "__main__":
    run_evaluation()