import pandas as pd
import numpy as np
import json
from sklearn.linear_model import LinearRegression
from sklearn.metrics import r2_score

# ========================== CONFIG ==========================
CSV_PATH = "final2.csv"                    # ← Change if your file name is different
OUTPUT_JSON = "minstrel_advanced.json"

MAX_CPU_LOAD = 75
MAX_RAM_LOAD = 75
# ============================================================

print("Loading dataset...")
df = pd.read_csv(CSV_PATH)

# Remove invalid rows
df = df[(df['tokens'] > 0) & 
        (df['ttft_sec'] > 0) & 
        (df['stream_speed_tps'] > 0.5)].copy()

print(f"Original rows: {len(df)}")

# Compute decode time
df['decode_time_sec'] = df['tokens'] / df['stream_speed_tps']

# === FILTER: Keep only reasonable loads (as requested) ===
df = df[(df['cpu_load'] <= MAX_CPU_LOAD) & 
        (df['ram_load'] <= MAX_RAM_LOAD)].copy()

print(f"Rows after filtering (cpu≤{MAX_CPU_LOAD}, ram≤{MAX_RAM_LOAD}): {len(df)}")

if len(df) < 200:
    print("Warning: Very few rows left after filtering. Consider lowering the max load thresholds.")

# ====================== PREFILL MODEL ======================
print("\nTraining Prefill (TTFT) model...")

X_pp = df[['prompt_length', 'cpu_load', 'ram_load']].values
y_pp = df['ttft_sec'].values

model_pp = LinearRegression().fit(X_pp, y_pp)
pred_pp = model_pp.predict(X_pp)
r2_pp = r2_score(y_pp, pred_pp)

print(f"Prefill R² = {r2_pp:.4f}")
print(f"Coefficients:")
print(f"  θ_prompt   = {model_pp.coef_[0]:.6f}")
print(f"  θ_cpu      = {model_pp.coef_[1]:.6f}")
print(f"  θ_ram      = {model_pp.coef_[2]:.6f}")
print(f"  intercept  = {model_pp.intercept_:.6f}")

# ====================== DECODE MODEL ======================
print("\nTraining Decode model...")

X_d = df[['prompt_length', 'tokens', 'cpu_load', 'ram_load']].values
y_d = df['decode_time_sec'].values

model_d = LinearRegression().fit(X_d, y_d)
pred_d = model_d.predict(X_d)
r2_d = r2_score(y_d, pred_d)

print(f"Decode R² = {r2_d:.4f}")
print(f"Coefficients:")
print(f"  θ_prompt   = {model_d.coef_[0]:.6f}")
print(f"  θ_output   = {model_d.coef_[1]:.6f}")
print(f"  θ_cpu      = {model_d.coef_[2]:.6f}")
print(f"  θ_ram      = {model_d.coef_[3]:.6f}")
print(f"  intercept  = {model_d.intercept_:.6f}")

# ====================== SAVE MODEL ======================
coefficients = {
    "prefill": {
        "theta_prompt": float(model_pp.coef_[0]),
        "theta_cpu": float(model_pp.coef_[1]),
        "theta_ram": float(model_pp.coef_[2]),
        "intercept": float(model_pp.intercept_),
        "r2": float(r2_pp)
    },
    "decode": {
        "theta_prompt": float(model_d.coef_[0]),
        "theta_output": float(model_d.coef_[1]),
        "theta_cpu": float(model_d.coef_[2]),
        "theta_ram": float(model_d.coef_[3]),
        "intercept": float(model_d.intercept_),
        "r2": float(r2_d)
    },
    "max_cpu_load": MAX_CPU_LOAD,
    "max_ram_load": MAX_RAM_LOAD,
    "n_samples": len(df),
    "note": "Advanced Minstrel with load features (cpu and ram load)"
}

with open(OUTPUT_JSON, "w") as f:
    json.dump(coefficients, f, indent=2)

print(f"\n✅ Advanced Minstrel model saved to: {OUTPUT_JSON}")

# ====================== PREDICTION FUNCTION ======================
def predict_latency(prompt_length: int, expected_output_tokens: int, 
                   cpu_load: float = 30, ram_load: float = 30):
    """
    Predict latency before running inference.
    cpu_load and ram_load should be your current device values (0-100).
    """
    # Prefill prediction
    t_prefill = (coefficients["prefill"]["theta_prompt"] * prompt_length +
                 coefficients["prefill"]["theta_cpu"] * cpu_load +
                 coefficients["prefill"]["theta_ram"] * ram_load +
                 coefficients["prefill"]["intercept"])

    # Decode prediction
    t_decode = (coefficients["decode"]["theta_prompt"] * prompt_length +
                coefficients["decode"]["theta_output"] * expected_output_tokens +
                coefficients["decode"]["theta_cpu"] * cpu_load +
                coefficients["decode"]["theta_ram"] * ram_load +
                coefficients["decode"]["intercept"])

    t_total = t_prefill + t_decode

    return {
        "prefill_sec": round(max(t_prefill, 0), 3),
        "decode_sec": round(max(t_decode, 0), 3),
        "total_sec": round(max(t_total, 0), 3),
        "estimated_tps": round(expected_output_tokens / t_decode, 2) if t_decode > 0 else 0
    }

# Test example
example = predict_latency(prompt_length=512, expected_output_tokens=128, 
                         cpu_load=25, ram_load=35)
print("\nExample prediction (prompt=512 tokens, output=128 tokens, cpu=25%, ram=35%):")
print(example)