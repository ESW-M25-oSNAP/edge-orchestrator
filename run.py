#!/usr/bin/env python3
import subprocess
import re
import os
import csv
import sys
import time

# --- Configuration ---
DEVICE_ID = "RZCXA1RT62E"
OUTPUT_FILE = "cpu1_logic_av.csv"
REMOTE_PATH = "/data/local/tmp/cppllama-bundle"

# --- CPU/RAM Measurement Logic ---

def run_adb(command):
    try:
        result = subprocess.check_output(f"adb -s {DEVICE_ID} shell \"{command}\"", shell=True)
        return result.decode('utf-8').strip()
    except:
        return None

def get_measured_cpu_load():
    """Calculates current normalized CPU workload (Performance Units)."""
    def get_stats():
        data = run_adb("cat /proc/stat")
        if not data: return {}
        stats = {}
        for line in data.split('\n'):
            if line.startswith('cpu') and not line.startswith('cpu '):
                parts = line.split()
                stats[parts[0]] = {'total': sum(int(p) for p in parts[1:8]), 'idle': int(parts[4])}
        return stats

    def get_freqs():
        freqs = {}
        policies = run_adb("ls /sys/devices/system/cpu/cpufreq/ | grep policy")
        if not policies: return freqs
        for policy in policies.split():
            cpu_list = run_adb(f"cat /sys/devices/system/cpu/cpufreq/{policy}/related_cpus")
            freq = run_adb(f"cat /sys/devices/system/cpu/cpufreq/{policy}/scaling_cur_freq")
            if cpu_list and freq:
                freq_mhz = int(freq) / 1000
                for cpu in cpu_list.split():
                    freqs[f"cpu{cpu}"] = freq_mhz
        return freqs

    s1, f1 = get_stats(), get_freqs()
    time.sleep(0.5)
    s2, f2 = get_stats(), get_freqs()

    total_perf, total_freq = 0, 0
    for core in s1:
        if core in s2:
            diff_t = s2[core]['total'] - s1[core]['total']
            diff_i = s2[core]['idle'] - s1[core]['idle']
            if diff_t > 0:
                usage = (1 - (diff_i / diff_t))
                avg_f = (f1.get(core, 0) + f2.get(core, 0)) / 2
                total_perf += (usage * avg_f)
                total_freq += avg_f
    
    return (total_perf / total_freq * 1e8) if total_freq else 0

def get_measured_ram_available():
    """Gets current MemAvailable from /proc/meminfo."""
    data = run_adb("cat /proc/meminfo")
    if data:
        match = re.search(r'MemAvailable:\s+(\d+)', data)
        return int(match.group(1)) if match else -1
    return -1

# --- Performance Parsing Logic ---

def parse_llama_perf(device, local_file="stats.txt"):
    subprocess.run(f"adb -s {device} pull {REMOTE_PATH}/llama.cpp/stats.txt {local_file}", 
                   shell=True, capture_output=True)
    if not os.path.exists(local_file): return None

    with open(local_file, "r") as f:
        text = " ".join([ln.strip() for ln in f.readlines()[-15:]])

    prompt = re.search(r"prompt eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)", text)
    ev = re.search(r"eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*runs\s*\(\s*([\d.]+)", text)
    load = re.search(r"load time\s*=\s*([\d.]+)\s*ms", text)

    p_ms = float(prompt.group(1)) if prompt else 0
    e_ms = float(ev.group(1)) if ev else 0
    e_runs = int(ev.group(2)) if ev else 0
    e_pt = float(ev.group(3)) if ev else 0
    
    ttft_warm = (p_ms + e_pt) / 1000.0
    stream_speed = (e_runs / (e_ms / 1000.0)) if e_ms > 0 else 0.0

    return {"ttft": ttft_warm, "speed": stream_speed, "tokens": e_runs}

# --- Main Execution ---

def main():
    if len(sys.argv) != 2:
        print("Usage: python run.py prompt_list.txt")
        sys.exit(1)

    with open(sys.argv[1], 'r') as f:
        prompts = [l.strip() for l in f if l.strip()]

    file_exists = os.path.isfile(OUTPUT_FILE)
    headers = ['target_cpu', 'target_ram', 'measured_perf_hz', 'measured_ram_kb', 'tokens', 'ttft_sec', 'speed_tps', 'execution_time_sec']

    if not file_exists:
        with open(OUTPUT_FILE, 'w', newline='') as f:
            writer = csv.writer(f)
            writer.writerow(headers)

    load_range_cpu = range(10, 100, 10)
    load_range_ram = range(10, 100, 10)

    for cpu_target in load_range_cpu:
        for ram_target in load_range_ram:
            print(f"\n>>> Setting Load: CPU {cpu_target}%, RAM {ram_target}%")
            
            subprocess.Popen(f"adb -s {DEVICE_ID} shell '{REMOTE_PATH}/loadgen {cpu_target} 10 &'", shell=True)
            subprocess.Popen(f"adb -s {DEVICE_ID} shell '{REMOTE_PATH}/ramload {ram_target} 10 &'", shell=True)
            
            time.sleep(5) 

            # --- Updated Execution Block in run.py ---

            for i, prompt in enumerate(prompts):
                curr_cpu_perf = get_measured_cpu_load()
                curr_ram_kb = get_measured_ram_available()

                print(f"  Running SLM with prompt {i+1}...")
                
                # 1. Escaping double quotes in the prompt for the shell
                safe_prompt = prompt.replace('"', '\\"')
                
                # 2. Including LD_LIBRARY_PATH and absolute paths to prevent "file not found" errors
                cmd = (
                    f'adb -s {DEVICE_ID} shell "'
                    f'export LD_LIBRARY_PATH={REMOTE_PATH}/llama.cpp/build/bin/:' # Added library path
                    f'$LD_LIBRARY_PATH && '
                    f'cd {REMOTE_PATH}/llama.cpp && '
                    f'./build/bin/llama-cli '
                    f'-m {REMOTE_PATH}/llama.cpp/models/llama-3.2-3b-instruct-q4_k_m.gguf ' # Absolute model path
                    f'-p \\"{safe_prompt}\\" '
                    f'--temp 0 -no-cnv --log-file stats.txt"'
                )
                
                start_exec = time.time()
                # Capture stderr to see why it's failing
                result = subprocess.run(cmd, shell=True, capture_output=True, text=True)
                end_exec = time.time()
                
                exec_duration = end_exec - start_exec
                
                # Check if the command actually succeeded
                if result.returncode != 0:
                    print(f"    ERROR: llama-cli failed with code {result.returncode}")
                    print(f"    Stderr: {result.stderr[:200]}") # Debug the crash
                    continue 

                perf = parse_llama_perf(DEVICE_ID)
                # ... rest of the logging logic

                if perf:
                    with open(OUTPUT_FILE, 'a', newline='') as f:
                        writer = csv.writer(f)
                        writer.writerow([
                            cpu_target, 
                            ram_target, 
                            f"{curr_cpu_perf:.2f}", 
                            curr_ram_kb, 
                            perf['tokens'], 
                            f"{perf['ttft']:.3f}", 
                            f"{perf['speed']:.2f}",
                            f"{exec_duration:.2f}" # Logging the wall-clock execution time
                        ])
                    print(f"    Done: {perf['speed']:.2f} tps | Time: {exec_duration:.2f}s")

            subprocess.run(f"adb -s {DEVICE_ID} shell pkill -f loadgen", shell=True)
            subprocess.run(f"adb -s {DEVICE_ID} shell pkill -f ramload", shell=True)
            time.sleep(2)

if __name__ == "__main__":
    main()
