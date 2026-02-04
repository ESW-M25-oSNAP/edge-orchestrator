#!/usr/bin/env python3
"""
train_thompson_sampler.py - Thompson Sampler Training Script for v6p

This script performs systematic training of the Thompson Sampler across different
CPU and RAM load points. It:
1. Iterates through CPU/RAM load combinations
2. Runs prompts from RQ2 folder at each load point
3. Collects actual latency metrics (TTFT, TPS)
4. Performs feedback loop to update Thompson Sampler knowledge matrices

Based on host_harness_final.py pattern with Thompson Sampler integration.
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
DEFAULT_DEVICE_ID = "9688d142"
DEFAULT_OUTPUT_FILE = "thompson_training_data.csv"
DEFAULT_PROMPT_FILE = "tests/RQ2/prompt_list.txt"
THOMPSON_BIN = "/data/local/tmp/cppllama-bundle/llama.cpp/thompson"
LLAMA_DIR = "/data/local/tmp/cppllama-bundle/llama.cpp"
LOAD_STABILIZATION_TIME = 3  # seconds

class Colors:
    """ANSI color codes for terminal output"""
    HEADER = '\033[95m'
    OKBLUE = '\033[94m'
    OKCYAN = '\033[96m'
    OKGREEN = '\033[92m'
    WARNING = '\033[93m'
    FAIL = '\033[91m'
    ENDC = '\033[0m'
    BOLD = '\033[1m'
    UNDERLINE = '\033[4m'


def log_info(msg):
    """Print info message"""
    print(f"{Colors.OKBLUE}[INFO]{Colors.ENDC} {msg}")


def log_success(msg):
    """Print success message"""
    print(f"{Colors.OKGREEN}[SUCCESS]{Colors.ENDC} {msg}")


def log_warning(msg):
    """Print warning message"""
    print(f"{Colors.WARNING}[WARNING]{Colors.ENDC} {msg}")


def log_error(msg):
    """Print error message"""
    print(f"{Colors.FAIL}[ERROR]{Colors.ENDC} {msg}")


def parse_llama_perf_from_file(device: str,
                              remote_path=f"{LLAMA_DIR}/stats.txt",
                              local_file="stats.txt"):
    """Parse llama.cpp performance statistics from device."""
    subprocess.run(f"adb -s {device} pull {remote_path} {local_file}",
                   shell=True, capture_output=True)

    if not os.path.exists(local_file):
        log_error("No stats.txt found")
        return None

    with open(local_file, "r", encoding="utf-8", errors="ignore") as f:
        text = " ".join([ln.strip() for ln in f.readlines()[-15:]])

    def f(x): return float(x) if x else 0.0
    def i(x): return int(float(x)) if x else 0

    # Extract all key stats
    sampling = re.search(r"sampling time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*runs\s*\(\s*([\d.]+)\s*ms per token", text)
    load     = re.search(r"load time\s*=\s*([\d.]+)\s*ms", text)
    prompt   = re.search(r"prompt eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*tokens\s*\(\s*([\d.]+)\s*ms per token", text)
    ev       = re.search(r"eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*runs\s*\(\s*([\d.]+)\s*ms per token", text)
    total    = re.search(r"total time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*tokens", text)

    # Parse safely
    sampling_total_ms = f(sampling.group(1)) if sampling else 0
    sampling_runs     = i(sampling.group(2)) if sampling else 0
    sampling_pt_ms    = f(sampling.group(3)) if sampling else 0

    load_ms           = f(load.group(1)) if load else 0

    prompt_total_ms   = f(prompt.group(1)) if prompt else 0
    prompt_tokens     = i(prompt.group(2)) if prompt else 0
    prompt_pt_ms      = f(prompt.group(3)) if prompt else 0

    eval_total_ms     = f(ev.group(1)) if ev else 0
    eval_runs         = i(ev.group(2)) if ev else 0
    eval_pt_ms        = f(ev.group(3)) if ev else 0

    total_ms          = f(total.group(1)) if total else 0
    total_tokens      = i(total.group(2)) if total else eval_runs

    # Derived metrics
    ttft_warm_ms  = prompt_total_ms + eval_pt_ms + sampling_pt_ms
    ttft_cold_ms  = load_ms + ttft_warm_ms
    ttft_final_ms = 0.6 * ttft_cold_ms + 0.4 * ttft_warm_ms

    stream_speed  = (total_tokens / (total_ms / 1000.0)) if total_ms > 0 else 0.0

    return {
        "load_time_ms": load_ms,
        "prompt_eval_ms": prompt_total_ms,
        "prompt_per_token_ms": prompt_pt_ms,
        "eval_total_ms": eval_total_ms,
        "eval_runs": eval_runs,
        "eval_per_token_ms": eval_pt_ms,
        "sampling_total_ms": sampling_total_ms,
        "sampling_runs": sampling_runs,
        "sampling_per_token_ms": sampling_pt_ms,
        "tokens": total_tokens,
        "total_time_ms": total_ms,
        "ttft_warm": ttft_warm_ms / 1000.0,
        "ttft_cold": ttft_cold_ms / 1000.0,
        "ttft_final": ttft_final_ms / 1000.0,
        "stream_speed": stream_speed,
    }


def get_cpu_load(device):
    """Get current CPU load percentage from device."""
    try:
        result = subprocess.run(
            f'adb -s {device} shell "cat /proc/stat | head -1"',
            shell=True, capture_output=True, text=True, timeout=10
        )
        if result.returncode == 0:
            # Parse CPU stats
            fields = result.stdout.strip().split()
            if len(fields) >= 5:
                user = int(fields[1])
                nice = int(fields[2])
                system = int(fields[3])
                idle = int(fields[4])
                total = user + nice + system + idle
                if total > 0:
                    cpu_load = 100.0 * (1.0 - idle / total)
                    return cpu_load
        return -1
    except:
        return -1


def get_ram_percent(device):
    """Get RAM usage percentage from device."""
    try:
        result = subprocess.run(
            f'adb -s {device} shell "cat /proc/meminfo"',
            shell=True, capture_output=True, text=True, timeout=10
        )
        if result.returncode == 0:
            mem_total = None
            mem_available = None
            for line in result.stdout.split('\n'):
                if 'MemTotal:' in line:
                    mem_total = int(re.search(r'(\d+)', line).group(1))
                elif 'MemAvailable:' in line:
                    mem_available = int(re.search(r'(\d+)', line).group(1))
            
            if mem_total and mem_available:
                ram_percent = 100.0 * (1.0 - mem_available / mem_total)
                return ram_percent
        return -1
    except:
        return -1


def run_slm_and_time(device, prompt, max_tokens):
    """Run SLM on device and measure timing."""
    
    # Escape prompt properly - replace double quotes with single quotes to avoid shell issues
    prompt_escaped = prompt.replace('"', "'")
    
    cmd = (
        f'adb -s {device} shell "'
        f'cd {LLAMA_DIR} && '
        f'export LD_LIBRARY_PATH={LLAMA_DIR}/build/bin/ && '
        f'./build/bin/llama-cli -n {max_tokens} '
        f'-m models/llama-3.2-3b-instruct-q4_k_m.gguf '
        f'-p \\"{prompt_escaped}\\" '
        f'-no-cnv --log-timestamps --log-file stats.txt"'
    )
    
    log_info(f"Running SLM on device (max_tokens={max_tokens})...")
    
    start_time = time.time()
    
    try:
        # Capture output to avoid clutter, but show progress
        result = subprocess.run(cmd, shell=True, capture_output=True, text=True)
        end_time = time.time()
        total_time = end_time - start_time

        log_info(f"  Return code: {result.returncode}")
        log_info(f"  Total execution time: {total_time:.2f} sec")

        if result.returncode != 0:
            log_error(f"SLM execution failed with return code {result.returncode}")
            if result.stderr:
                log_error(f"  Error: {result.stderr[:200]}")
            return None

        log_success(f"SLM executed successfully in {total_time:.2f}s")

        # Parse performance metrics from the stats file
        perf = parse_llama_perf_from_file(device)
        if not perf:
            log_error("Failed to parse performance metrics from stats.txt")
            return None

        log_info(f"  TTFT (final): {perf['ttft_final']:.3f} sec")
        log_info(f"  Stream speed: {perf['stream_speed']:.2f} tokens/sec")
        log_info(f"  Tokens generated: {perf['tokens']}")

        return perf

    except Exception as e:
        log_error(f"Exception during SLM execution: {e}")
        return None


def thompson_feedback(device, cpu_norm, ram_norm, prompt_norm, actual_ttft, actual_speed):
    """Perform Thompson Sampler feedback training on device."""
    
    cmd = (
        f'adb -s {device} shell "'
        f'cd {LLAMA_DIR} && '
        f'export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH && '
        f'{THOMPSON_BIN} train {cpu_norm} {ram_norm} {prompt_norm} {actual_ttft} {actual_speed}"'
    )
    
    try:
        result = subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=30)
        
        if result.returncode == 0:
            log_success(f"Thompson feedback successful (TTFT={actual_ttft:.3f}s, TPS={actual_speed:.2f})")
            return True
        else:
            log_error(f"Thompson feedback failed: {result.stderr[:200]}")
            return False
            
    except Exception as e:
        log_error(f"Exception during Thompson feedback: {e}")
        return False


def thompson_predict(device, cpu_norm, ram_norm, prompt_norm):
    """Get Thompson Sampler prediction BEFORE running inference."""
    
    cmd = (
        f'adb -s {device} shell "'
        f'cd {LLAMA_DIR} && '
        f'export LD_LIBRARY_PATH=./build/bin:$LD_LIBRARY_PATH && '
        f'{THOMPSON_BIN} score {cpu_norm} {ram_norm} {prompt_norm}"'
    )
    
    try:
        result = subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=30)
        
        if result.returncode == 0:
            # Parse output: "predicted_ttft predicted_tps"
            output = result.stdout.strip()
            parts = output.split()
            if len(parts) >= 2:
                predicted_ttft = float(parts[0])
                predicted_tps = float(parts[1])
                log_info(f"Thompson prediction: TTFT={predicted_ttft:.3f}s, TPS={predicted_tps:.2f}")
                return predicted_ttft, predicted_tps
            else:
                log_error(f"Unexpected Thompson output format: {output}")
                return None, None
        else:
            log_error(f"Thompson prediction failed: {result.stderr[:200]}")
            return None, None
            
    except Exception as e:
        log_error(f"Exception during Thompson prediction: {e}")
        return None, None


def start_load(device, cpu_pct, ram_pct):
    """Start CPU and RAM load generators on device."""
    
    log_info(f"Starting load generators: CPU={cpu_pct}%, RAM={ram_pct}%")
    
    # Start loadgen (CPU)
    loadgen_proc = subprocess.Popen(
        f"adb -s {device} shell 'cd {LLAMA_DIR} && ./loadgen {cpu_pct} 8 &'",
        shell=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL
    )
    
    # Start ramload (RAM)
    ramload_proc = subprocess.Popen(
        f"adb -s {device} shell 'cd {LLAMA_DIR} && ./ramload {ram_pct} 8 &'",
        shell=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL
    )
    
    # Wait for stabilization
    log_info(f"Waiting {LOAD_STABILIZATION_TIME}s for load stabilization...")
    time.sleep(LOAD_STABILIZATION_TIME)
    
    return loadgen_proc, ramload_proc


def stop_load(device, loadgen_proc, ramload_proc):
    """Stop load generators on device."""
    
    log_info("Stopping load generators...")
    
    # Kill processes on device
    subprocess.run(f"adb -s {device} shell pkill -f loadgen", shell=True, capture_output=True)
    subprocess.run(f"adb -s {device} shell pkill -f ramload", shell=True, capture_output=True)
    
    # Terminate local process handles
    try:
        loadgen_proc.terminate()
        ramload_proc.terminate()
    except:
        pass


def main():
    parser = argparse.ArgumentParser(
        description="Train Thompson Sampler with systematic CPU/RAM load variation"
    )
    parser.add_argument(
        "--device",
        default=DEFAULT_DEVICE_ID,
        help=f"Device serial ID (default: {DEFAULT_DEVICE_ID})"
    )
    parser.add_argument(
        "--prompts",
        default=DEFAULT_PROMPT_FILE,
        help=f"Path to prompt list file (default: {DEFAULT_PROMPT_FILE})"
    )
    parser.add_argument(
        "--output",
        default=DEFAULT_OUTPUT_FILE,
        help=f"Output CSV file (default: {DEFAULT_OUTPUT_FILE})"
    )
    parser.add_argument(
        "--cpu-start",
        type=int,
        default=1,
        help="Starting CPU load percentage (default: 1)"
    )
    parser.add_argument(
        "--cpu-end",
        type=int,
        default=100,
        help="Ending CPU load percentage (default: 100)"
    )
    parser.add_argument(
        "--cpu-step",
        type=int,
        default=6,
        help="CPU load step size (default: 6)"
    )
    parser.add_argument(
        "--ram-start",
        type=int,
        default=1,
        help="Starting RAM load percentage (default: 1)"
    )
    parser.add_argument(
        "--ram-end",
        type=int,
        default=100,
        help="Ending RAM load percentage (default: 100)"
    )
    parser.add_argument(
        "--ram-step",
        type=int,
        default=6,
        help="RAM load step size (default: 6)"
    )
    
    args = parser.parse_args()
    
    # Validate device
    result = subprocess.run("adb devices", shell=True, capture_output=True, text=True)
    if args.device not in result.stdout:
        log_error(f"Device {args.device} not found in adb devices")
        sys.exit(1)
    
    # Read prompts
    if not os.path.exists(args.prompts):
        log_error(f"Prompt file not found: {args.prompts}")
        sys.exit(1)
    
    try:
        with open(args.prompts, 'r', encoding='utf-8') as f:
            content = f.read()
        # Split by ENDOFPROMPT delimiter (same as original testing script)
        prompts = [p.strip() for p in content.split('ENDOFPROMPT') if p.strip()]
    except Exception as e:
        log_error(f"Failed to read prompts: {e}")
        sys.exit(1)
    
    if not prompts:
        log_error("No prompts found in file")
        sys.exit(1)
    
    log_info(f"Loaded {len(prompts)} prompts")
    
    # Initialize CSV output
    try:
        with open(args.output, 'w', newline='', encoding='utf-8') as f:
            writer = csv.writer(f)
            writer.writerow([
                'iteration', 'cpu_load_target', 'ram_load_target',
                'cpu_load_actual', 'ram_load_actual',
                'prompt_number', 'max_tokens', 'prompt_length', 'prompt_preview',
                'predicted_ttft', 'predicted_tps',
                'actual_ttft', 'actual_tps', 'tokens',
                'ttft_error', 'tps_error',
                'ttft_abs_error', 'tps_abs_error',
                'cpu_norm', 'ram_norm', 'prompt_norm',
                'feedback_success'
            ])
        log_success(f"Initialized output file: {args.output}")
    except Exception as e:
        log_error(f"Failed to create output file: {e}")
        sys.exit(1)
    
    # Banner
    print(f"\n{Colors.BOLD}{'='*80}{Colors.ENDC}")
    print(f"{Colors.BOLD}Thompson Sampler Training Script (with Prediction Validation){Colors.ENDC}")
    print(f"{Colors.BOLD}{'='*80}{Colors.ENDC}")
    print(f"Device: {args.device}")
    print(f"Prompts: {len(prompts)} from {args.prompts}")
    print(f"CPU Load Range: {args.cpu_start}-{args.cpu_end}% (step {args.cpu_step})")
    print(f"RAM Load Range: {args.ram_start}-{args.ram_end}% (step {args.ram_step})")
    print(f"Output: {args.output}")
    print(f"{Colors.BOLD}{'='*80}{Colors.ENDC}\n")
    
    iteration = 0
    
    # Generate all load point combinations
    load_points = []
    for cpu_target in range(args.cpu_start, args.cpu_end + 1, args.cpu_step):
        for ram_target in range(args.ram_start, args.ram_end + 1, args.ram_step):
            load_points.append((cpu_target, ram_target))
    
    # Randomize load points (like original host_harness)
    random.shuffle(load_points)
    
    total_load_points = len(load_points)
    total_iterations = total_load_points * len(prompts)
    
    log_info(f"Randomized {total_load_points} load points for training")
    
    # Main training loop: iterate over RANDOMIZED load points (OUTER LOOP)
    for load_idx, (cpu_target, ram_target) in enumerate(load_points, 1):
            
        print(f"\n{Colors.HEADER}{'='*80}{Colors.ENDC}")
        print(f"{Colors.HEADER}Load Point {load_idx}/{total_load_points}: CPU={cpu_target}%, RAM={ram_target}%{Colors.ENDC}")
        print(f"{Colors.HEADER}{'='*80}{Colors.ENDC}")
        
        # Start load generators
        loadgen_proc, ramload_proc = start_load(args.device, cpu_target, ram_target)
        
        try:
            # Process each prompt at this load point (INNER LOOP)
            for prompt_idx, prompt in enumerate(prompts, 1):
                iteration += 1
                
                # Calculate max_tokens: 100 for first prompt, increment by 50 for each subsequent prompt
                # This matches the original testing pattern: 100, 150, 200, ...
                max_tokens = 100 + (prompt_idx - 1) * 50
                
                print(f"\n{Colors.OKCYAN}--- Iteration {iteration}/{total_iterations} ---{Colors.ENDC}")
                print(f"{Colors.OKCYAN}Prompt {prompt_idx}/{len(prompts)}: {prompt[:60]}... (max_tokens={max_tokens}){Colors.ENDC}")
                
                # Measure actual CPU/RAM load
                cpu_actual = get_cpu_load(args.device)
                ram_actual = get_ram_percent(args.device)
                
                log_info(f"Actual load: CPU={cpu_actual:.1f}%, RAM={ram_actual:.1f}%")
                
                # Normalize features for Thompson Sampler
                cpu_norm = cpu_actual / 100.0 if cpu_actual > 0 else cpu_target / 100.0
                ram_norm = ram_actual / 100.0 if ram_actual > 0 else ram_target / 100.0
                prompt_length = len(prompt)
                prompt_norm = min(prompt_length / 500.0, 1.0)  # Normalize to ~500 chars
                
                # STEP 1: Get Thompson prediction BEFORE running inference
                predicted_ttft, predicted_tps = thompson_predict(args.device, cpu_norm, ram_norm, prompt_norm)
                
                # STEP 2: Run SLM with appropriate max_tokens
                perf = run_slm_and_time(args.device, prompt, max_tokens)
                
                if perf:
                    # Calculate prediction errors
                    actual_ttft = perf['ttft_final']
                    actual_tps = perf['stream_speed']
                    ttft_error = (predicted_ttft - actual_ttft) if predicted_ttft is not None else None
                    tps_error = (predicted_tps - actual_tps) if predicted_tps is not None else None
                    ttft_abs_error = abs(ttft_error) if ttft_error is not None else None
                    tps_abs_error = abs(tps_error) if tps_error is not None else None
                    
                    # Display comparison
                    if predicted_ttft is not None:
                        log_info(f"TTFT: Predicted={predicted_ttft:.3f}s, Actual={actual_ttft:.3f}s, Error={ttft_error:.3f}s, Abs Error={ttft_abs_error:.3f}s")
                        log_info(f"TPS:  Predicted={predicted_tps:.2f}, Actual={actual_tps:.2f}, Error={tps_error:.2f}, Abs Error={tps_abs_error:.2f}")
                    
                    # STEP 3: Perform Thompson Sampler feedback
                    feedback_success = thompson_feedback(
                        args.device,
                        cpu_norm,
                        ram_norm,
                        prompt_norm,
                        actual_ttft,
                        actual_tps
                    )
                    
                    # Log to CSV with predictions
                    with open(args.output, 'a', newline='', encoding='utf-8') as f:
                        writer = csv.writer(f)
                        writer.writerow([
                            iteration,
                            cpu_target,
                            ram_target,
                            f"{cpu_actual:.2f}" if cpu_actual > 0 else "N/A",
                            f"{ram_actual:.2f}" if ram_actual > 0 else "N/A",
                            prompt_idx,
                            max_tokens,
                            prompt_length,
                            prompt[:50],
                            f"{predicted_ttft:.3f}" if predicted_ttft is not None else "N/A",
                            f"{predicted_tps:.2f}" if predicted_tps is not None else "N/A",
                            f"{actual_ttft:.3f}",
                            f"{actual_tps:.2f}",
                            perf['tokens'],
                            f"{ttft_error:.3f}" if ttft_error is not None else "N/A",
                            f"{tps_error:.2f}" if tps_error is not None else "N/A",
                            f"{ttft_abs_error:.3f}" if ttft_abs_error is not None else "N/A",
                            f"{tps_abs_error:.2f}" if tps_abs_error is not None else "N/A",
                            f"{cpu_norm:.4f}",
                            f"{ram_norm:.4f}",
                            f"{prompt_norm:.4f}",
                            "Yes" if feedback_success else "No"
                        ])
                    
                    log_success(f"✓ Logged iteration {iteration}")
                else:
                    log_warning(f"✗ Failed to collect metrics for iteration {iteration}")
                    
                    # Log failure
                    with open(args.output, 'a', newline='', encoding='utf-8') as f:
                        writer = csv.writer(f)
                        writer.writerow([
                            iteration,
                            cpu_target,
                            ram_target,
                            f"{cpu_actual:.2f}" if cpu_actual > 0 else "N/A",
                            f"{ram_actual:.2f}" if ram_actual > 0 else "N/A",
                            prompt_idx,
                            max_tokens,
                            prompt_length,
                            prompt[:50],
                            f"{predicted_ttft:.3f}" if predicted_ttft is not None else "N/A",
                            f"{predicted_tps:.2f}" if predicted_tps is not None else "N/A",
                            "FAILED",
                            "FAILED",
                            "FAILED",
                            "N/A",
                            "N/A",
                            "N/A",  # ttft_abs_error
                            "N/A",  # tps_abs_error
                            f"{cpu_norm:.4f}",
                            f"{ram_norm:.4f}",
                            f"{prompt_norm:.4f}",
                            "No"
                        ])
                
                # Brief pause between prompts
                time.sleep(2)
                
        finally:
            # Stop load generators after processing all prompts at this load point
            stop_load(args.device, loadgen_proc, ramload_proc)
            time.sleep(2)  # Brief pause before next load point
    
    # Final summary
    print(f"\n{Colors.BOLD}{Colors.OKGREEN}{'='*80}{Colors.ENDC}")
    print(f"{Colors.BOLD}{Colors.OKGREEN}Training Complete!{Colors.ENDC}")
    print(f"{Colors.BOLD}{Colors.OKGREEN}{'='*80}{Colors.ENDC}")
    print(f"Total iterations: {iteration}")
    print(f"Results saved to: {args.output}")
    print(f"Thompson Sampler knowledge matrices updated on device: {args.device}")
    print()


if __name__ == "__main__":
    main()
