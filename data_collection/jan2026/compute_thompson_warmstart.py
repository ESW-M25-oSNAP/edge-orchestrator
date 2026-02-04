#!/usr/bin/env python3
"""
compute_thompson_warmstart.py - Compute Thompson Sampler Warm Start Matrices

This script processes all dataset-*.csv files in the jan2026 folder and computes
the Ridge Regression initialization matrices for the Thompson Sampler.

Output format matches the C/C++ array format used in thompson_solver.cpp
"""

import pandas as pd
import numpy as np
import glob
import os

def compute_warmstart_matrices(dataset_files):
    """
    Compute A and b matrices from multiple CSV files.
    
    Args:
        dataset_files: List of CSV file paths
        
    Returns:
        A: 4x4 precision matrix
        b_ttft: 4-element reward vector for TTFT
        b_ss: 4-element reward vector for TPS (stream speed)
    """
    
    # Initialize accumulation matrices
    A = np.eye(4)  # Start with Identity matrix
    b_ttft = np.zeros(4)
    b_ss = np.zeros(4)
    
    total_rows = 0
    
    print("Processing datasets...")
    for filepath in sorted(dataset_files):
        filename = os.path.basename(filepath)
        
        try:
            # Read CSV
            df = pd.read_csv(filepath)
            
            # Build feature matrix X: [1, cpu/100, ram/100, prompt_len/1000]
            X = np.column_stack([
                np.ones(len(df)),
                df['cpu_load'].values / 100.0,
                df['ram_load'].values / 100.0,
                df['prompt_length'].values / 1000.0
            ])
            
            # Target vectors
            y_ttft = df['ttft_sec'].values
            y_tps = df['stream_speed_tps'].values
            
            # Accumulate A += X^T @ X
            A += X.T @ X
            
            # Accumulate b_ttft += X^T @ y_ttft
            b_ttft += X.T @ y_ttft
            
            # Accumulate b_ss += X^T @ y_tps
            b_ss += X.T @ y_tps
            
            rows = len(df)
            total_rows += rows
            print(f"  ✓ {filename}: {rows} observations")
            
        except Exception as e:
            print(f"  ✗ Error processing {filename}: {e}")
    
    print(f"\nTotal observations processed: {total_rows}")
    
    return A, b_ttft, b_ss


def print_matrices_c_format(A, b_ttft, b_ss):
    """Print matrices in C/C++ array format."""
    
    print("\n" + "="*80)
    print("THOMPSON SAMPLER WARM START VALUES")
    print("="*80)
    
    print("\n// Precision Matrix (shared for TTFT and TPS)")
    print("double A_ttft_init[DIM][DIM] = {")
    for i, row in enumerate(A):
        if i < len(A) - 1:
            print("    {" + ", ".join(f"{val:.6f}" for val in row) + "},")
        else:
            print("    {" + ", ".join(f"{val:.6f}" for val in row) + "}")
    print("};")
    
    print("\ndouble A_ss_init[DIM][DIM] = {")
    for i, row in enumerate(A):
        if i < len(A) - 1:
            print("    {" + ", ".join(f"{val:.6f}" for val in row) + "},")
        else:
            print("    {" + ", ".join(f"{val:.6f}" for val in row) + "}")
    print("};")
    
    print("\n// Reward vectors (separate for TTFT and TPS)")
    print("double b_ttft_init[DIM] = {" + ", ".join(f"{val:.6f}" for val in b_ttft) + "};")
    print("double b_ss_init[DIM] = {" + ", ".join(f"{val:.6f}" for val in b_ss) + "};")
    
    print("\n" + "="*80)
    print("VERIFICATION")
    print("="*80)
    
    # Compute theta_MAP = A^-1 * b for interpretation
    try:
        A_inv = np.linalg.inv(A)
        theta_ttft = A_inv @ b_ttft
        theta_ss = A_inv @ b_ss
        
        print("\nθ_MAP for TTFT (coefficients):")
        print(f"  Intercept:     {theta_ttft[0]:8.4f} seconds")
        print(f"  CPU (per %):   {theta_ttft[1]:8.4f} seconds")
        print(f"  RAM (per %):   {theta_ttft[2]:8.4f} seconds")
        print(f"  Prompt (per char): {theta_ttft[3]:8.6f} seconds")
        
        print("\nθ_MAP for TPS (coefficients):")
        print(f"  Intercept:     {theta_ss[0]:8.4f} tokens/sec")
        print(f"  CPU (per %):   {theta_ss[1]:8.4f} tokens/sec")
        print(f"  RAM (per %):   {theta_ss[2]:8.4f} tokens/sec")
        print(f"  Prompt (per char): {theta_ss[3]:8.6f} tokens/sec")
        
        # Average values (from bias term accumulation)
        n_observations = A[0, 0] - 1  # Subtract identity
        avg_ttft = b_ttft[0] / n_observations
        avg_tps = b_ss[0] / n_observations
        
        print("\nDataset Statistics:")
        print(f"  Observations:  {int(n_observations)}")
        print(f"  Average TTFT:  {avg_ttft:.3f} seconds")
        print(f"  Average TPS:   {avg_tps:.2f} tokens/sec")
        
    except np.linalg.LinAlgError:
        print("\n⚠ Warning: Matrix is singular, cannot compute θ_MAP")


def main():
    # Find all dataset CSV files
    dataset_pattern = "dataset-*.csv"
    dataset_files = glob.glob(dataset_pattern)
    
    if not dataset_files:
        print(f"Error: No files matching '{dataset_pattern}' found in current directory")
        print("Please run this script from the jan2026 directory:")
        print("  cd data_collection/jan2026")
        print("  python3 compute_thompson_warmstart.py")
        return 1
    
    print(f"Found {len(dataset_files)} dataset files")
    
    # Compute matrices
    A, b_ttft, b_ss = compute_warmstart_matrices(dataset_files)
    
    # Print in C format
    print_matrices_c_format(A, b_ttft, b_ss)
    
    print("\n" + "="*80)
    print("NEXT STEPS")
    print("="*80)
    print("\n1. Copy the values above")
    print("2. Update thompson_solver.cpp (lines 33-48):")
    print("   File: networking/v6p/core_implementation/thompson_solver.cpp")
    print("\n3. Rebuild the Thompson binary:")
    print("   cd networking/v6p/build_system")
    print("   bash build.sh")
    print("\n4. Deploy to device:")
    print("   cd networking/v6p/deployment_scripts")
    print("   bash deploy.sh")
    
    # Save to file as well
    output_file = "thompson_warmstart_values.txt"
    with open(output_file, 'w') as f:
        import sys
        from io import StringIO
        
        # Redirect stdout to capture the output
        old_stdout = sys.stdout
        sys.stdout = f
        
        print_matrices_c_format(A, b_ttft, b_ss)
        
        sys.stdout = old_stdout
    
    print(f"\n✓ Values also saved to: {output_file}")
    
    return 0


if __name__ == "__main__":
    exit(main())
