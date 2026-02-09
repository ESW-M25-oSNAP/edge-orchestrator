import subprocess
import re
import os
import csv
import time
import random
from datetime import datetime

# Configuration
DEVICES = ["9688d142", "RZCXA1RT62E", "RZCT90P1WAK"] 
PROMPT_FILE = "prompt_list.txt"
OUTPUT_CSV = "roundrobin_evaluation2.csv"

# Load Sets
RAM_SETS = [[35,40,45,50,55,60,65,70,75,80], [31,36,41,46,51,56,61,66,71,76,81], [32,37,42,47,52,57,62,67,72,77,82]]
CPU_SETS = [[35,40,45,50,55,60,65,70,75,80], [31,36,41,46,51,56,61,66,71,76,81], [32,37,42,47,52,57,62,67,72,77,82]]

def run_evaluation():
    try:
        with open(PROMPT_FILE, 'r', encoding='utf-8') as f:
            # Read the entire file and split by the custom delimiter
            content = f.read()
            prompts = [p.strip() for p in content.split("ENDOFPROMPT") if p.strip()]
    except Exception as e:
        print(f"Failed to read prompts: {e}")
        return

    if not prompts:
        print("No prompts found in file.")
        return

    print(f"\n🚀 Starting Evaluation: {len(prompts)} prompts total.")
    
    file_exists = os.path.isfile(OUTPUT_CSV)
    with open(OUTPUT_CSV, 'a', newline='') as csvfile:
        writer = csv.writer(csvfile)
        if not file_exists:
            writer.writerow([
                "timestamp", "cpu1", "ram1", "cpu2", "ram2", "cpu3", "ram3", 
                "orchestratingdevice", "winningdevice", "prompt_number", "actual_latency"
            ])

        # --- OUTERMOST LOOP: PROMPTS ---
        for p_idx, prompt in enumerate(prompts):
            print(f"\n[PROMPT {p_idx+1}/{len(prompts)}] Starting configuration suite...")
            
            # Reset Load Sets for each prompt to ensure all combinations are tested
            c_cpu = [list(s) for s in CPU_SETS]
            c_ram = [list(s) for s in RAM_SETS]

            while all(len(s) >= 3 for s in c_ram):
                s_ram = [random.sample(c_ram[i], 3) for i in range(3)]
                while all(len(s) >= 3 for s in c_cpu):
                    s_cpu = [random.sample(c_cpu[i], 3) for i in range(3)]

                    for r_idx in range(3):
                        for c_idx in range(3):
                            rv = [s_ram[0][r_idx], s_ram[1][r_idx], s_ram[2][r_idx]]
                            cv = [s_cpu[0][c_idx], s_cpu[1][c_idx], s_cpu[2][c_idx]]

                            print(f"\n  [CONFIG] RAM={rv} CPU={cv}")
                            
                            # Apply loads
                            for i in range(3):
                                subprocess.Popen(f"adb -s {DEVICES[i]} shell 'cd /data/local/tmp/cppllama-bundle && ./loadgen {cv[i]} 4 &'", shell=True, stderr=subprocess.DEVNULL)
                                subprocess.Popen(f"adb -s {DEVICES[i]} shell 'cd /data/local/tmp/cppllama-bundle && ./ramload {rv[i]} 4 &'", shell=True, stderr=subprocess.DEVNULL)
                            
                            time.sleep(15) 

                            # --- TRIGGER ORCHESTRATOR ---
                            print(f"    Triggering Orchestrator for: \"{prompt}...\"")
                            cmd = f"../build_system/build-tools/trigger_orchestrator 2 \"{prompt}\"" 
                            # Start the timer here
                            start_time = time.time()
                            proc = subprocess.Popen(cmd, shell=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

                            # Parse Targets
                            orch_dev = "N/A"
                            win_dev = "N/A"
                            actual_lat = "N/A"

                            while True:
                                line = proc.stdout.readline()
                                if not line and proc.poll() is not None: break
                                if line:
                                    line_strip = line.strip()
                                    print(f"      > {line_strip}") 

                                    clean_line = re.compile(r'\x1B(?:[@-Z\\-_]|\[[0-?]*[ -/]*[@-~])').sub('', line_strip)
                                    # 1. Extract Orchestrating Device
                                    # Looking for: 2026-02-09 07:09:25 [Device1]
                                    orch_match = re.search(r"\[(Device\d+)\]", clean_line)
                                    if orch_match and orch_dev == "N/A":
                                        orch_dev = orch_match.group(1)

                                    # 2. Extract Winning Device (Improved)
                                    # Primary: Matches "[WINNER] Device2"
                                    # Secondary: Matches "Winner was Device2 - Sending feedback"
                                    win_match = re.search(r"\[WINNER\]\s+(Device\d+)", clean_line) or \
                                                re.search(r"Winner was\s+(Device\d+)", clean_line)
                                    if win_match:
                                        win_dev = win_match.group(1)

                            # End the timer here
                            end_time = time.time()
                            actual_lat = end_time - start_time

                            writer.writerow([
                                datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
                                cv[0], rv[0], cv[1], rv[1], cv[2], rv[2],
                                orch_dev, win_dev, p_idx + 1, actual_lat
                            ])
                            csvfile.flush()
                            
                            # Cleanup loads immediately after each prompt execution
                            for i in range(3): 
                                subprocess.run(f"adb -s {DEVICES[i]} shell 'pkill loadgen; pkill ramload'", shell=True, stderr=subprocess.DEVNULL)

                    for i in range(3):
                        for v in s_cpu[i]: c_cpu[i].remove(v)

                c_cpu = [list(s) for s in CPU_SETS]
                for i in range(3):
                    for v in s_ram[i]: c_ram[i].remove(v)

if __name__ == "__main__":
    run_evaluation()