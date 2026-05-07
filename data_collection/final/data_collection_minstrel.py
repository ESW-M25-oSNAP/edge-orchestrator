#!/usr/bin/env python3
"""
profile_minstrel_clean.py - Clean data collection for Minstrel predictor
Run this WITHOUT loadgen/ramload for stable baseline.
"""

import subprocess
import csv
import time
import re
import os
from pathlib import Path

DEVICE_ID = "9688d142"                    # ← your device
MODEL_PATH = "/data/local/tmp/cppllama-bundle/llama.cpp/models/llama-3.2-3b-instruct-q4_k_m.gguf"
OUTPUT_CSV = "minstrel_clean_dataset.csv"

# Vary output length systematically (this is what Minstrel needs!)
OUTPUT_LENGTHS = [16, 32, 64, 128, 256]

# Prompt templates (you can add your own real prompts later)
PROMPTS = [
    "Explain the benefits of exercise in one paragraph.",
    "Write a short story about a robot learning to cook.",
    "What are the main causes of climate change?",
    "Describe the process of photosynthesis step by step.",
    "Give me a Python function to reverse a string."
] * 3  # repeat to get more samples

def get_token_count(prompt: str) -> int:
    """Quick character-based approximation (good enough for now)"""
    return len(prompt.split()) + 10  # rough tokens

def parse_llama_timing(log_file="stats.txt"):
    """Extract clean TTFT and decode speed from llama.cpp stats"""
    if not os.path.exists(log_file):
        return None
    with open(log_file, "r", encoding="utf-8", errors="ignore") as f:
        text = f.read()

    prompt_match = re.search(r"prompt eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*tokens", text)
    eval_match   = re.search(r"eval time\s*=\s*([\d.]+)\s*ms\s*/\s*(\d+)\s*runs", text)
    total_match  = re.search(r"total time\s*=\s*([\d.]+)\s*ms", text)

    if not prompt_match or not eval_match:
        return None

    prompt_ms = float(prompt_match.group(1))
    prompt_tokens = int(prompt_match.group(2))
    eval_ms = float(eval_match.group(1))
    eval_tokens = int(eval_match.group(2))
    total_ms = float(total_match.group(1)) if total_match else prompt_ms + eval_ms

    ttft_sec = prompt_ms / 1000.0
    decode_time_sec = eval_ms / 1000.0
    stream_tps = eval_tokens / decode_time_sec if decode_time_sec > 0 else 0.0

    return {
        "prompt_tokens": prompt_tokens,
        "output_tokens": eval_tokens,
        "ttft_sec": round(ttft_sec, 6),
        "decode_time_sec": round(decode_time_sec, 6),
        "stream_speed_tps": round(stream_tps, 4)
    }

def run_inference(prompt: str, max_tokens: int):
    cmd = (
        f'adb -s {DEVICE_ID} shell "'
        f'cd /data/local/tmp/cppllama-bundle/llama.cpp && '
        f'export LD_LIBRARY_PATH=build/bin && '
        f'./build/bin/llama-cli '
        f'-m {MODEL_PATH} '
        f'-p \\"{prompt}\\" '
        f'-n {max_tokens} '
        f'--temp 0.0 --log-timestamps --log-file /data/local/tmp/stats.txt '
        f'-c 2048 --no-cnv"'
    )

    # Warm-up run (important for stable timing)
    subprocess.run(cmd, shell=True, capture_output=True, timeout=60)

    # Real measured run
    result = subprocess.run(cmd, shell=True, capture_output=True, timeout=180)
    if result.returncode != 0:
        print("Inference failed")
        return None

    # Pull stats
    subprocess.run(f"adb -s {DEVICE_ID} pull /data/local/tmp/stats.txt stats.txt", shell=True, capture_output=True)
    return parse_llama_timing("stats.txt")

def main():
    Path(OUTPUT_CSV).unlink(missing_ok=True)
    with open(OUTPUT_CSV, 'w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['cpu_load', 'ram_load', 'ram_kb', 'tokens', 'prompt_length', 'ttft_sec', 'stream_speed_tps'])

    print(f"Starting clean Minstrel profiling → {OUTPUT_CSV}")
    print(f"Output lengths to test: {OUTPUT_LENGTHS}")

    for out_len in OUTPUT_LENGTHS:
        for prompt in PROMPTS:
            print(f"\nPrompt len={len(prompt)} chars | Output target={out_len} tokens")
            
            perf = run_inference(prompt, out_len)
            if not perf:
                continue

            # Simple device metrics (cpu_load and ram are optional for stable run)
            ram_kb = -1  # you can keep your get_ram_available_kb if you want
            cpu_load = 0   # we are running clean

            with open(OUTPUT_CSV, 'a', newline='') as f:
                writer = csv.writer(f)
                writer.writerow([
                    cpu_load,
                    0,  # ram_load placeholder
                    ram_kb,
                    perf["output_tokens"],
                    perf["prompt_tokens"],
                    perf["ttft_sec"],
                    perf["stream_speed_tps"]
                ])

            print(f"  ✓ TTFT={perf['ttft_sec']:.2f}s | Speed={perf['stream_speed_tps']:.1f} tps | Tokens={perf['output_tokens']}")

    print(f"\n✅ Done! Collected clean dataset: {OUTPUT_CSV}")
    print("Now run the earlier training script on this new file.")

if __name__ == "__main__":
    main()