import pandas as pd
import numpy as np
import json

# ========================== CONFIG ==========================
CSV_PATH = "final2.csv"          # ← CHANGE THIS to your CSV file path
OUTPUT_JSON = "minstrel_coefficients.json"  # where to save the trained model

# ============================================================

print("Loading data...")
df = pd.read_csv(CSV_PATH)

# Basic sanity check
print(f"Total rows loaded: {len(df):,}")
print(df.head())

# ====================== DATA PREPARATION ======================
# We already know:
#   prompt_length = l_p
#   tokens        = l_d (output tokens, excluding prompt)
#   ttft_sec      = prefill time
#   stream_speed_tps = decode tokens/sec

# Compute decode_time_sec = l_d / TPS
df['decode_time_sec'] = df['tokens'] / df['stream_speed_tps']

# Safety filter: remove any bad rows (zero or negative speed, zero output tokens)
valid = (df['stream_speed_tps'] > 0) & (df['tokens'] > 0)
df = df[valid].copy()

print(f"Rows after cleaning: {len(df):,} (removed {len(valid) - valid.sum()} bad rows)")

# ====================== FIT PREFILL MODEL ======================
# Minstrel prefill:  ttft_sec = θ₀ * prompt_length + θ₁
X_pp = df[['prompt_length']].values.astype(float)
y_pp = df['ttft_sec'].values.astype(float)

# Add bias column (for intercept)
X_pp_bias = np.c_[X_pp, np.ones_like(X_pp)]

# Solve least squares
theta_pp, residuals, _, _ = np.linalg.lstsq(X_pp_bias, y_pp, rcond=None)
theta0, theta1 = theta_pp

# R² for quality check
y_pred_pp = X_pp_bias @ theta_pp
ss_res_pp = np.sum((y_pp - y_pred_pp)**2)
ss_tot_pp = np.sum((y_pp - y_pp.mean())**2)
r2_pp = 1 - (ss_res_pp / ss_tot_pp)

print("\n=== PREFILL MODEL (TTFT) ===")
print(f"θ₀ (prompt_length coeff) = {theta0:.8f}")
print(f"θ₁ (intercept)            = {theta1:.8f}")
print(f"R² = {r2_pp:.4f}  (closer to 1.0 is better)")

# ====================== FIT DECODE MODEL ======================
# Minstrel decode:  decode_time_sec = θ₂ * prompt_length + θ₃ * output_tokens + θ₄
X_d = df[['prompt_length', 'tokens']].values.astype(float)   # tokens = l_d
y_d = df['decode_time_sec'].values.astype(float)

# Add bias column
X_d_bias = np.c_[X_d, np.ones(X_d.shape[0])]

theta_d, residuals_d, _, _ = np.linalg.lstsq(X_d_bias, y_d, rcond=None)
theta2, theta3, theta4 = theta_d

# R²
y_pred_d = X_d_bias @ theta_d
ss_res_d = np.sum((y_d - y_pred_d)**2)
ss_tot_d = np.sum((y_d - y_d.mean())**2)
r2_d = 1 - (ss_res_d / ss_tot_d)

print("\n=== DECODE MODEL ===")
print(f"θ₂ (prompt_length coeff)  = {theta2:.8f}")
print(f"θ₃ (output_tokens coeff)  = {theta3:.8f}")
print(f"θ₄ (intercept)            = {theta4:.8f}")
print(f"R² = {r2_d:.4f}  (closer to 1.0 is better)")

# ====================== SAVE MODEL ======================
coefficients = {
    "theta0": float(theta0),
    "theta1": float(theta1),
    "theta2": float(theta2),
    "theta3": float(theta3),
    "theta4": float(theta4),
    "r2_prefill": float(r2_pp),
    "r2_decode": float(r2_d),
    "n_samples": len(df),
    "note": "Minstrel-style predictor for Llama 3.2 3B on your Android device"
}

with open(OUTPUT_JSON, "w") as f:
    json.dump(coefficients, f, indent=2)

print(f"\n✅ Minstrel model trained and saved to: {OUTPUT_JSON}")
print("You can now load this JSON in your Android app for instant latency predictions.")

# ====================== EXAMPLE PREDICTION ======================
def predict_latency(prompt_length: int, expected_output_tokens: int):
    t_prefill = theta0 * prompt_length + theta1
    t_decode  = theta2 * prompt_length + theta3 * expected_output_tokens + theta4
    t_total   = t_prefill + t_decode
    return {
        "prefill_sec": round(t_prefill, 3),
        "decode_sec": round(t_decode, 3),
        "total_sec": round(t_total, 3),
        "estimated_tps": round(expected_output_tokens / t_decode, 1) if t_decode > 0 else 0
    }

# Test with a realistic example
example = predict_latency(prompt_length=512, expected_output_tokens=128)
print("\nExample prediction (prompt=512 tokens, output=128 tokens):")
print(example)