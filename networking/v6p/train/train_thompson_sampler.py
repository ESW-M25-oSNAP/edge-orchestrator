#!/usr/bin/env python3
"""
train_thompson_sampler.py - Thompson Sampler Training Script for v6p
Updated with high-fidelity CPU (Perf Hz) and RAM (KB) measurement logic.
"""

import subprocess
import re
import os
import csv
import sys
import time
import argparse
import random
from pathlib import Path

# Default Constants
DEFAULT_DEVICE_ID = "9688d142" # Updated to match run.py
DEFAULT_OUTPUT_FILE = "thompson_training_data_high_fid_1586.csv"
DEFAULT_PROMPT_FILE = "../tests/RQ1/prompt_list.txt"
THOMPSON_BIN = "/data/local/tmp/cppllama-bundle/llama.cpp/thompson"
LLAMA_DIR = "/data/local/tmp/cppllama-bundle/llama.cpp"
REMOTE_PATH = "/data/local/tmp/cppllama-bundle"

class Colors:
    HEADER = '\033[95m'
    OKBLUE = '\033[94m'
    OKCYAN = '\033[96m'
    OKGREEN = '\033[92m'
    WARNING = '\033[93m'
    FAIL = '\033[91m'
    ENDC = '\033[0m'
    BOLD = '\033[1m'

# --- High-Fidelity Measurement Logic (from run.py) ---

def run_adb(device, command):
    try:
        result = subprocess.check_output(f"adb -s {device} shell \"{command}\"", shell=True)
        return result.decode('utf-8').strip()
    except:
        return None

def get_measured_cpu_load(device):
    """Calculates current normalized CPU workload (Performance Units/Hz)."""
    def get_stats():
        data = run_adb(device, "cat /proc/stat")
        if not data: return {}
        stats = {}
        for line in data.split('\n'):
            if line.startswith('cpu') and not line.startswith('cpu '):
                parts = line.split()
                stats[parts[0]] = {'total': sum(int(p) for p in parts[1:8]), 'idle': int(parts[4])}
        return stats

    def get_freqs():
        freqs = {}
        policies = run_adb(device, "ls /sys/devices/system/cpu/cpufreq/ | grep policy")
        if not policies: return freqs
        for policy in policies.split():
            cpu_list = run_adb(device, f"cat /sys/devices/system/cpu/cpufreq/{policy}/related_cpus")
            freq = run_adb(device, f"cat /sys/devices/system/cpu/cpufreq/{policy}/scaling_cur_freq")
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
    
    # Return raw metric (Hz-like scale) as used in run.py
    return (total_perf / total_freq * 1e8) if total_freq else 0

def get_measured_ram_available(device):
    """Gets current MemAvailable from /proc/meminfo in KB."""
    data = run_adb(device, "cat /proc/meminfo")
    if data:
        match = re.search(r'MemAvailable:\s+(\d+)', data)
        return int(match.group(1)) if match else -1
    return -1

# --- Performance Parsing ---

def parse_llama_perf(device, local_file="stats.txt"):
    subprocess.run(f"adb -s {device} pull {LLAMA_DIR}/stats.txt {local_file}",
                   shell=True, capture_output=True)
    if not os.path.exists(local_file): return None

    with open(local_file, "r", encoding="utf-8", errors="ignore") as f:
        lines = f.readlines()
        if not lines: return None
        text = " ".join([ln.strip() for ln in lines[-15:]])

    def f(x): return float(x) if x else 0.0
    def i(x): return int(float(x)) if x else 0

    sampling = re.search(r"sampling time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*runs\s*\(\s*([\d.]+)\s*ms per token", text)
    load     = re.search(r"load time\s*=\s*([\d.]+)\s*ms", text)
    prompt   = re.search(r"prompt eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*tokens\s*\(\s*([\d.]+)\s*ms per token", text)
    ev       = re.search(r"eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*runs\s*\(\s*([\d.]+)\s*ms per token", text)
    total    = re.search(r"total time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*tokens", text)

    if not prompt or not ev: return None

    load_ms         = f(load.group(1)) if load else 0
    prompt_total_ms = f(prompt.group(1))
    eval_pt_ms      = f(ev.group(3))
    sampling_pt_ms  = f(sampling.group(3)) if sampling else 0
    total_ms        = f(total.group(1)) if total else 0
    total_tokens    = i(total.group(2)) if total else i(ev.group(2))

    ttft_warm_ms  = prompt_total_ms + eval_pt_ms + sampling_pt_ms
    ttft_cold_ms  = load_ms + ttft_warm_ms
    ttft_final_ms = 0.6 * ttft_cold_ms + 0.4 * ttft_warm_ms
    stream_speed  = (total_tokens / (total_ms / 1000.0)) if total_ms > 0 else 0.0

    return {"ttft_final": ttft_final_ms / 1000.0, "stream_speed": stream_speed, "tokens": total_tokens}

# --- Thompson Interaction ---

def thompson_feedback(device, cpu_val, ram_val, prompt_len, ttft, speed):
    """
    Scale and send feedback to Thompson Solver.
    The solver logic: x = [1, cpu/100, ram/100, prompt_len/1000]
    Since we are using Raw Perf Hz and KB, we pass them as the base values.
    """
    cmd = (
        f'adb -s {device} shell "'
        f'cd {LLAMA_DIR} && '
        f'export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH && '
        f'{THOMPSON_BIN} train {cpu_val} {ram_val} {prompt_len} {ttft} {speed}"'
    )
    res = subprocess.run(cmd, shell=True, capture_output=True, text=True)
    return res.returncode == 0

def thompson_predict(device, cpu_val, ram_val, prompt_len, tokens):
    cmd = (
        f'adb -s {device} shell "'
        f'cd {LLAMA_DIR} && '
        f'export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH && '
        f'{THOMPSON_BIN} score {cpu_val} {ram_val} {prompt_len} {tokens}"'
    )
    res = subprocess.run(cmd, shell=True, capture_output=True, text=True)
    try:
        return float(res.stdout.strip())
    except:
        return None

# --- Main Logic ---

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--device", default=DEFAULT_DEVICE_ID)
    parser.add_argument("--prompts", default=DEFAULT_PROMPT_FILE)
    parser.add_argument("--output", default=DEFAULT_OUTPUT_FILE)
    args = parser.parse_args()

    # Load Prompts
    with open(args.prompts, 'r') as f:
        content = f.read()
        prompts = [p.strip() for p in content.split('ENDOFPROMPT') if p.strip()]

    headers = ['cpu_target', 'ram_target', 'actual_perf_hz', 'actual_ram_kb',
               'prompt_len', 'predicted_latency', 'actual_ttft', 'actual_tps', 'actual_latency_sec', 'feedback_ok']

    completed = set()
    file_exists = os.path.exists(args.output)
    if file_exists:
        with open(args.output, 'r', newline='') as f:
            for row in csv.DictReader(f):
                completed.add((int(row['cpu_target']), int(row['ram_target'])))
        print(f"Resuming: {len(completed)} (cpu, ram) combinations already complete.")
    else:
        with open(args.output, 'w', newline='') as f:
            csv.writer(f).writerow(headers)

    # Load Points
    cpu_targets = range(15, 86, 20)
    ram_targets = range(15, 86, 20)
    load_points = [(c, r) for c in cpu_targets for r in ram_targets if (c, r) not in completed]
    random.shuffle(load_points)

    for cpu_t, ram_t in load_points:
        print(f"\n{Colors.HEADER}>>> Load Point: CPU {cpu_t}% | RAM {ram_t}%{Colors.ENDC}")
        
        # Start Load
        subprocess.Popen(f"adb -s {args.device} shell '{REMOTE_PATH}/loadgen {cpu_t} 10 &'", shell=True)
        subprocess.Popen(f"adb -s {args.device} shell '{REMOTE_PATH}/ramload {ram_t} 10 &'", shell=True)
        time.sleep(8)

        for i, prompt in enumerate(prompts):
            # 1. Capture High-Fidelity Metrics
            perf_hz = get_measured_cpu_load(args.device)
            ram_kb = get_measured_ram_available(args.device)
            p_len = len(prompt)
            max_tokens = 100 + i * 50  # 100, 150, 200, ... matching training methodology
            
            # 2. Predict using scaled logic inside C++
            pred = thompson_predict(args.device, perf_hz, ram_kb, p_len, max_tokens)
            
            # 3. Run Inference
            safe_prompt = prompt.replace('"', "'")
            cmd = (
                f'adb -s {args.device} shell "'
                f'export LD_LIBRARY_PATH={LLAMA_DIR}/build/bin/ && '
                f'cd {LLAMA_DIR} && '
                f'./build/bin/llama-cli -n {max_tokens} -m models/llama-3.2-3b-instruct-q4_k_m.gguf '
                f'-p \\"{safe_prompt}\\" -no-cnv --log-file stats.txt --temp 0"'
            )
            
            print(f"  Iteration {i+1}: Measuring...")
            start_time = time.time()
            subprocess.run(cmd, shell=True, capture_output=True)
            actual_latency = time.time() - start_time
            perf = parse_llama_perf(args.device)

            if perf:
                # 4. Train Thompson Sampler
                success = thompson_feedback(args.device, perf_hz, ram_kb, p_len, perf['ttft_final'], perf['stream_speed'])
                
                with open(args.output, 'a', newline='') as f:
                    csv.writer(f).writerow([
                        cpu_t, ram_t, f"{perf_hz:.2f}", ram_kb, p_len, 
                        f"{pred:.3f}" if pred else "N/A", 
                        f"{perf['ttft_final']:.3f}", f"{perf['stream_speed']:.2f}", f"{actual_latency:.2f}", success
                    ])
                print(f"    {Colors.OKGREEN}Success: {perf['stream_speed']:.2f} TPS | TTFT: {perf['ttft_final']:.3f}s{Colors.ENDC}")

        # Cleanup Load
        subprocess.run(f"adb -s {args.device} shell pkill -f loadgen", shell=True)
        subprocess.run(f"adb -s {args.device} shell pkill -f ramload", shell=True)
        time.sleep(2)

if __name__ == "__main__":
    main()