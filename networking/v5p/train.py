import pandas as pd
import numpy as np

# 1. Load data
df = pd.read_csv('cpu1_logic.csv')

# 2. Scale features
X = np.zeros((len(df), 4))
X[:, 0] = 1.0                           # Constant
X[:, 1] = df['measured_perf_hz'] / 1000000000.0        # Normalize 0-100 to 0-1
X[:, 2] = df['measured_ram_kb'] / 1000000.0        # Normalize 0-100 to 0-1
X[:, 3] = df['tokens'] / 10000.0  # Scale tokens to a similar range

# 3. Targets
y_ttft = df['ttft_sec'].values
y_ss = df['speed_tps'].values

# 4. Compute A (Common for both)
A = np.eye(4) + (X.T @ X)

# 5. Compute b vectors
b_ttft = X.T @ y_ttft
b_ss = X.T @ y_ss

# --- Helper functions to print in C format ---

def print_c_matrix(name, matrix):
    print(f"double {name}[DIM][DIM] = {{")
    for i, row in enumerate(matrix):
        row_str = ", ".join([f"{val:.6f}" for val in row])
        ending = "}," if i < len(matrix) - 1 else "}"
        print(f"    {{{row_str}}}{ending}")
    print("};\n")

def print_c_vector(name, vector):
    vec_str = ", ".join([f"{val:.6f}" for val in vector])
    print(f"double {name}[DIM] = {{{vec_str}}};\n")

# --- Execution ---
print("#define DIM 4\n")
print_c_matrix("A_ttft_init", A)
print_c_matrix("A_ss_init", A)
print_c_vector("b_ttft_init", b_ttft)
print_c_vector("b_ss_init", b_ss)