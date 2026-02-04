import pandas as pd
import matplotlib.pyplot as plt

# ---------------------------------------------------------
# LOAD YOUR DATA
# ---------------------------------------------------------
# Make sure your file is in the same folder as this script
file_name = 'final.csv' 
df = pd.read_csv(file_name)

# ---------------------------------------------------------
# STEP 1: SANITY CHECK REPORT (The "Impossible" Values)
# ---------------------------------------------------------
print("--- SANITY CHECK REPORT ---")

# 1. Check for Percentage bounds (0-100%)
impossible_cpu = df[(df['cpu_load'] < 0) | (df['cpu_load'] > 100)]
impossible_ram = df[(df['ram_load'] < 0) | (df['ram_load'] > 100)]

# 2. Check for Time/Speed bounds
# ttft_sec cannot be negative. 
impossible_time = df[df['ttft_sec'] <= 0]
# stream_speed_tps cannot be negative.
impossible_speed = df[df['stream_speed_tps'] < 0]

print(f"Rows with Impossible CPU (>100 or <0): {len(impossible_cpu)}")
print(f"Rows with Impossible RAM (>100 or <0): {len(impossible_ram)}")
print(f"Rows with Impossible TTFT (<=0 sec):   {len(impossible_time)}")
print(f"Rows with Impossible Speed (<0 tps):    {len(impossible_speed)}")

# ---------------------------------------------------------
# STEP 2: VISUALIZATION
# ---------------------------------------------------------
fig, axes = plt.subplots(3, 2, figsize=(16, 18))
plt.subplots_adjust(hspace=0.4, wspace=0.3)

# Plot 1: Boxplot for TTFT (Spot outliers)
axes[0, 0].boxplot(df['ttft_sec'], vert=False)
axes[0, 0].set_title('1. Boxplot: Time to First Token (Seconds)')
axes[0, 0].set_xlabel('Seconds')

# Plot 2: Scatter - CPU vs Speed (The "Lazy Device" Check)
axes[0, 1].scatter(df['cpu_load'], df['stream_speed_tps'], alpha=0.5, s=10)
axes[0, 1].set_title('2. CPU Load vs Stream Speed (TPS)')
axes[0, 1].set_xlabel('CPU Load %')
axes[0, 1].set_ylabel('Stream Speed (TPS)')
# Note: Look for points in bottom-left (Low CPU + Low Speed)

# Plot 3: Scatter - Prompt Length vs TTFT (The "Hang" Check)
axes[1, 0].scatter(df['prompt_length'], df['ttft_sec'], alpha=0.5, s=10)
axes[1, 0].set_title('3. Prompt Length vs TTFT')
axes[1, 0].set_xlabel('Prompt Length (tokens)')
axes[1, 0].set_ylabel('TTFT (Seconds)')

# Plot 4: Scatter - TTFT vs Speed (The "Physics" Check)
axes[1, 1].scatter(df['ttft_sec'], df['stream_speed_tps'], alpha=0.5, s=10)
axes[1, 1].set_title('4. TTFT vs Stream Speed')
axes[1, 1].set_xlabel('TTFT (Seconds)')
axes[1, 1].set_ylabel('Stream Speed (TPS)')
# Note: Look for top-right points (High TTFT + High Speed) = suspicious.

# Plot 5: NEW - RAM Consistency Check (KB vs Load)
# This checks if the device is reporting memory correctly.
# It should be a perfect straight line. If it's a messy cloud, the sensor is broken.
axes[2, 0].scatter(df['ram_kb'], df['ram_load'], alpha=0.5, s=10, color='green')
axes[2, 0].set_title('5. RAM Consistency: KB vs Load %')
axes[2, 0].set_xlabel('RAM Used (KB)')
axes[2, 0].set_ylabel('RAM Load %')

# Plot 6: CPU Histogram (The "Wall" Check)
axes[2, 1].hist(df['cpu_load'], bins=50, color='skyblue', edgecolor='black')
axes[2, 1].set_title('6. Histogram: CPU Load Distribution')
axes[2, 1].set_xlabel('CPU Load %')

plt.show()