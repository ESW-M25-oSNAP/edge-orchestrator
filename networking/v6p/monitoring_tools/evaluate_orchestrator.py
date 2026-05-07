import subprocess
import re
import os
import csv
import time
import signal
import select
from datetime import datetime

# Configuration
DEVICES = ["9688d142", "RZCXA1RT62E", "RZCT90P1WAK"] 
PROMPT_FILE = "prompt_list.txt"
OUTPUT_CSV = "orchestrator_evaluation_serial_15_april.csv"

RAM_VALUES = [10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75]
CPU_VALUES = [10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75]
ORCH_TIMEOUT_SEC = 360

def run_evaluation():
    try:
        with open(PROMPT_FILE, 'r', encoding='utf-8') as f:
            content = f.read()
            prompts = [p.strip() for p in content.split("ENDOFPROMPT") if p.strip()]
    except Exception as e:
        print(f"Failed to read prompts: {e}")
        return

    if not prompts:
        print("No prompts found in file.")
        return

    print(f"\n🚀 Starting Serial Evaluation: {len(prompts)} prompts total.")
    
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
            print(f"\n[PROMPT {p_idx+1}/{len(prompts)}] Starting Serial Suite...")

            # --- RESTRUCTURED SERIAL ITERATION ---
            # Instead of one loop, we use staggered indices to ensure different loads
            for load_idx in range(len(CPU_VALUES)):
                # Device 1 uses the current index
                # Device 2 uses the index shifted by 1
                # Device 3 uses the index shifted by 2
                idx1 = load_idx
                idx2 = (load_idx + 1) % len(CPU_VALUES)
                idx3 = (load_idx + 2) % len(CPU_VALUES)

                cv = [CPU_VALUES[idx1], CPU_VALUES[idx2], CPU_VALUES[idx3]]
                rv = [RAM_VALUES[idx1], RAM_VALUES[idx2], RAM_VALUES[idx3]]

                print(f"\n  [CONFIG {load_idx+1}] RAM={rv} CPU={cv}")
                
                # Apply loads
                for i in range(3):
                    subprocess.Popen(f"adb -s {DEVICES[i]} shell 'cd /data/local/tmp/cppllama-bundle && ./loadgen {cv[i]} 4 &'", shell=True, stderr=subprocess.DEVNULL)
                    subprocess.Popen(f"adb -s {DEVICES[i]} shell 'cd /data/local/tmp/cppllama-bundle && ./ramload {rv[i]} 4 &'", shell=True, stderr=subprocess.DEVNULL)
                
                time.sleep(20) # Allow loads to stabilize

                # --- TRIGGER ORCHESTRATOR ---
                print(f"    Triggering Orchestrator...")
                cmd = f"../build_system/build-tools/trigger_orchestrator 2 \"{prompt}\"" 
                start_time = time.time() # Start timer
                proc = subprocess.Popen(
                    cmd,
                    shell=True,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    text=True,
                    start_new_session=True,
                )

                # We always invoke device index 2 in this script, so keep a stable fallback.
                orch_dev = DEVICES[2]
                win_dev = "N/A"
                saw_success = False
                timed_out = False
                deadline = start_time + ORCH_TIMEOUT_SEC

                while True:
                    # Exit when process is done and no more output to read
                    if proc.poll() is not None:
                        remaining = proc.stdout.read() if proc.stdout else ""
                        if remaining:
                            for raw_line in remaining.splitlines():
                                print(f"      > {raw_line}")
                        break

                    # Hard timeout so evaluator does not hang forever in interactive/blocked runs
                    if time.time() > deadline:
                        timed_out = True
                        print(f"      > [TIMEOUT] Orchestrator exceeded {ORCH_TIMEOUT_SEC}s. Terminating this run.")
                        try:
                            os.killpg(proc.pid, signal.SIGTERM)
                        except Exception:
                            proc.terminate()
                        try:
                            proc.wait(timeout=5)
                        except subprocess.TimeoutExpired:
                            try:
                                os.killpg(proc.pid, signal.SIGKILL)
                            except Exception:
                                proc.kill()
                        break

                    if not proc.stdout:
                        continue

                    ready, _, _ = select.select([proc.stdout], [], [], 1.0)
                    if not ready:
                        continue

                    line = proc.stdout.readline()
                    if line:
                        line_strip = line.strip()
                        print(f"      > {line_strip}") 

                        # Strip ANSI codes and parse
                        clean_line = re.compile(r'\x1B(?:[@-Z\\-_]|\[[0-?]*[ -/]*[@-~])').sub('', line_strip)
                        
                        orch_match = re.search(r"\[(Device\d+)\]", clean_line)
                        if orch_match and orch_dev == "N/A":
                            orch_dev = orch_match.group(1)

                        # Fallback for trigger_orchestrator output style:
                        # "Triggering orchestration on device: <serial>"
                        orch_serial_match = re.search(r"Triggering orchestration on device:\s*(\S+)", clean_line)
                        if orch_serial_match and orch_dev == "N/A":
                            orch_dev = orch_serial_match.group(1)

                        win_match = re.search(r"\[WINNER\]\s+(Device\d+)", clean_line) or \
                                    re.search(r"Winner was\s+(Device\d+)", clean_line)
                        if win_match:
                            win_dev = win_match.group(1)

                        if "Command executed successfully" in clean_line:
                            saw_success = True

                # In llama-cli single-device mode there is no explicit winner line.
                # If run succeeded and orchestrating device is known, treat it as winner.
                if win_dev == "N/A" and orch_dev != "N/A" and saw_success:
                    win_dev = orch_dev

                if timed_out and win_dev == "N/A":
                    win_dev = "TIMEOUT"

                if not timed_out and not saw_success and win_dev == "N/A":
                    win_dev = "FAILED"

                end_time = time.time()
                actual_lat = end_time - start_time

                # Log results
                writer.writerow([
                    datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
                    cv[0], rv[0], cv[1], rv[1], cv[2], rv[2],
                    orch_dev, win_dev, p_idx + 1, actual_lat
                ])
                csvfile.flush()
                
                # Cleanup loads
                for i in range(3): 
                    subprocess.run(f"adb -s {DEVICES[i]} shell 'pkill loadgen; pkill ramload'", shell=True, stderr=subprocess.DEVNULL)

if __name__ == "__main__":
    run_evaluation()