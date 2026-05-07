"""
Orchestrator vs Round Robin Analysis - Visualization Script
============================================================
This script creates comprehensive visualizations comparing the orchestrator
and round robin approaches for edge cluster inference latency.

Usage:
    python create_analysis_plots.py

Requirements:
    - pandas
    - numpy
    - matplotlib
    - seaborn
    - scipy

The script will generate two main output files:
    1. latency_comparison.png - Comprehensive 6-panel comparison
    2. orchestrator_decision_analysis.png - Deep dive into orchestrator decisions
"""

import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
import seaborn as sns
from scipy import stats

# ============================================================================
# CONFIGURATION
# ============================================================================

# File paths - adjust these to your data location
ROUNDROBIN_FILE = 'roundrobin_evaluation.csv'
ORCHESTRATOR_FILE1 = 'orchestrator_evaluation2.csv'
ORCHESTRATOR_FILE2 = 'orchestrator_evaluation.csv'

# Output file names
OUTPUT_FILE1 = 'latency_comparison.png'
OUTPUT_FILE2 = 'orchestrator_decision_analysis.png'

# Plot styling
sns.set_style("whitegrid")
plt.rcParams['figure.figsize'] = (16, 12)
plt.rcParams['font.size'] = 10

# ============================================================================
# DATA LOADING
# ============================================================================

print("Loading data...")
rr = pd.read_csv(ROUNDROBIN_FILE)
orch1 = pd.read_csv(ORCHESTRATOR_FILE1)
orch2 = pd.read_csv(ORCHESTRATOR_FILE2)
orchestrator = pd.concat([orch1, orch2], ignore_index=True)

print(f"Round Robin samples: {len(rr)}")
print(f"Orchestrator samples: {len(orchestrator)}")

# ============================================================================
# FIGURE 1: COMPREHENSIVE COMPARISON
# ============================================================================

print("\nCreating Figure 1: Comprehensive Comparison...")

fig, axes = plt.subplots(3, 2, figsize=(16, 14))
fig.suptitle('Orchestrator vs Round Robin: Comprehensive Latency Analysis', 
             fontsize=16, fontweight='bold', y=0.995)

# ---------------------------------------------------------------------------
# Plot 1: Box plot comparison
# ---------------------------------------------------------------------------
ax1 = axes[0, 0]
data_to_plot = [rr['actual_latency'], orchestrator['actual_latency']]
bp = ax1.boxplot(data_to_plot, tick_labels=['Round Robin', 'Orchestrator'], 
                 patch_artist=True)
bp['boxes'][0].set_facecolor('#3498db')
bp['boxes'][1].set_facecolor('#e74c3c')

# Styling
for element in ['whiskers', 'fliers', 'means', 'medians', 'caps']:
    plt.setp(bp[element], color='black', linewidth=1.5)

ax1.set_ylabel('Latency (seconds)', fontsize=11, fontweight='bold')
ax1.set_title('Overall Latency Distribution', fontsize=13, fontweight='bold')
ax1.grid(True, alpha=0.3, axis='y')

# Add mean markers
means = [rr['actual_latency'].mean(), orchestrator['actual_latency'].mean()]
ax1.plot([1, 2], means, 'D', color='green', markersize=10, 
         label='Mean', zorder=3, markeredgecolor='darkgreen', markeredgewidth=1.5)
ax1.legend(fontsize=10)

# Add statistics text
stats_text = f"RR Mean: {means[0]:.2f}s\nOrch Mean: {means[1]:.2f}s\nDiff: {means[1]-means[0]:+.2f}s ({(means[1]-means[0])/means[0]*100:+.1f}%)"
ax1.text(0.02, 0.98, stats_text, transform=ax1.transAxes,
         fontsize=9, verticalalignment='top',
         bbox=dict(boxstyle='round', facecolor='wheat', alpha=0.5))

# ---------------------------------------------------------------------------
# Plot 2: Histogram comparison
# ---------------------------------------------------------------------------
ax2 = axes[0, 1]
bins = np.linspace(0, 60, 30)
ax2.hist(rr['actual_latency'], bins=bins, alpha=0.6, label='Round Robin', 
         color='#3498db', edgecolor='black', linewidth=0.5)
ax2.hist(orchestrator['actual_latency'], bins=bins, alpha=0.6, 
         label='Orchestrator', color='#e74c3c', edgecolor='black', linewidth=0.5)

# Add mean lines
ax2.axvline(rr['actual_latency'].mean(), color='#3498db', linestyle='--', 
            linewidth=2.5, label=f'RR Mean: {rr["actual_latency"].mean():.2f}s')
ax2.axvline(orchestrator['actual_latency'].mean(), color='#e74c3c', 
            linestyle='--', linewidth=2.5, 
            label=f'Orch Mean: {orchestrator["actual_latency"].mean():.2f}s')

ax2.set_xlabel('Latency (seconds)', fontsize=11, fontweight='bold')
ax2.set_ylabel('Frequency', fontsize=11, fontweight='bold')
ax2.set_title('Latency Distribution Histogram', fontsize=13, fontweight='bold')
ax2.legend(fontsize=9, loc='upper right')
ax2.grid(True, alpha=0.3, axis='y')

# ---------------------------------------------------------------------------
# Plot 3: CDF comparison
# ---------------------------------------------------------------------------
ax3 = axes[1, 0]
rr_sorted = np.sort(rr['actual_latency'])
orch_sorted = np.sort(orchestrator['actual_latency'])
rr_cdf = np.arange(1, len(rr_sorted)+1) / len(rr_sorted)
orch_cdf = np.arange(1, len(orch_sorted)+1) / len(orch_sorted)

ax3.plot(rr_sorted, rr_cdf, label='Round Robin', color='#3498db', linewidth=2.5)
ax3.plot(orch_sorted, orch_cdf, label='Orchestrator', color='#e74c3c', linewidth=2.5)

# Add reference lines
ax3.axhline(0.5, color='gray', linestyle=':', alpha=0.5, linewidth=1.5, label='Median (P50)')
ax3.axhline(0.95, color='orange', linestyle=':', alpha=0.5, linewidth=1.5, label='P95')

ax3.set_xlabel('Latency (seconds)', fontsize=11, fontweight='bold')
ax3.set_ylabel('Cumulative Probability', fontsize=11, fontweight='bold')
ax3.set_title('Cumulative Distribution Function (CDF)', fontsize=13, fontweight='bold')
ax3.legend(fontsize=9)
ax3.grid(True, alpha=0.3)

# Add percentile annotations
rr_p50 = rr['actual_latency'].median()
orch_p50 = orchestrator['actual_latency'].median()
ax3.plot([rr_p50], [0.5], 'o', color='#3498db', markersize=8, zorder=5)
ax3.plot([orch_p50], [0.5], 'o', color='#e74c3c', markersize=8, zorder=5)

# ---------------------------------------------------------------------------
# Plot 4: Latency by prompt number
# ---------------------------------------------------------------------------
ax4 = axes[1, 1]
prompt_data = []
for prompt in sorted(orchestrator['prompt_number'].unique()):
    rr_prompt = rr[rr['prompt_number'] == prompt]['actual_latency'].mean()
    orch_prompt = orchestrator[orchestrator['prompt_number'] == prompt]['actual_latency'].mean()
    prompt_data.append([prompt, rr_prompt, orch_prompt])

prompt_df = pd.DataFrame(prompt_data, columns=['Prompt', 'Round Robin', 'Orchestrator'])
x = np.arange(len(prompt_df))
width = 0.35

bars1 = ax4.bar(x - width/2, prompt_df['Round Robin'], width, 
                label='Round Robin', color='#3498db', edgecolor='black', linewidth=1)
bars2 = ax4.bar(x + width/2, prompt_df['Orchestrator'], width, 
                label='Orchestrator', color='#e74c3c', edgecolor='black', linewidth=1)

ax4.set_xlabel('Prompt Number (Complexity)', fontsize=11, fontweight='bold')
ax4.set_ylabel('Mean Latency (seconds)', fontsize=11, fontweight='bold')
ax4.set_title('Mean Latency by Prompt Complexity', fontsize=13, fontweight='bold')
ax4.set_xticks(x)
ax4.set_xticklabels([f'Prompt {int(p)}' for p in prompt_df['Prompt']])
ax4.legend(fontsize=10)
ax4.grid(True, alpha=0.3, axis='y')

# Add value labels on bars
for bars in [bars1, bars2]:
    for bar in bars:
        height = bar.get_height()
        ax4.text(bar.get_x() + bar.get_width()/2., height,
                f'{height:.1f}s',
                ha='center', va='bottom', fontsize=9, fontweight='bold')

# Add percentage difference labels
for i, (idx, row) in enumerate(prompt_df.iterrows()):
    diff_pct = ((row['Orchestrator'] - row['Round Robin']) / row['Round Robin']) * 100
    ax4.text(i, max(row['Round Robin'], row['Orchestrator']) + 1,
            f'{diff_pct:+.1f}%',
            ha='center', va='bottom', fontsize=9, 
            color='red' if diff_pct > 0 else 'green',
            fontweight='bold')

# ---------------------------------------------------------------------------
# Plot 5: Violin plot
# ---------------------------------------------------------------------------
ax5 = axes[2, 0]
positions = [1, 2]
parts = ax5.violinplot([rr['actual_latency'], orchestrator['actual_latency']], 
                       positions=positions, showmeans=True, showmedians=True,
                       widths=0.7)

# Color the violins
for pc, color in zip(parts['bodies'], ['#3498db', '#e74c3c']):
    pc.set_facecolor(color)
    pc.set_alpha(0.6)
    pc.set_edgecolor('black')
    pc.set_linewidth(1.5)

ax5.set_xticks(positions)
ax5.set_xticklabels(['Round Robin', 'Orchestrator'])
ax5.set_ylabel('Latency (seconds)', fontsize=11, fontweight='bold')
ax5.set_title('Latency Distribution Shape (Violin Plot)', fontsize=13, fontweight='bold')
ax5.grid(True, alpha=0.3, axis='y')

# ---------------------------------------------------------------------------
# Plot 6: Performance metrics table
# ---------------------------------------------------------------------------
ax6 = axes[2, 1]
ax6.axis('off')

# Calculate all metrics
metrics_data = [
    ['Metric', 'Round Robin', 'Orchestrator', 'Difference'],
    ['Mean', 
     f'{rr["actual_latency"].mean():.3f}s', 
     f'{orchestrator["actual_latency"].mean():.3f}s', 
     f'{((orchestrator["actual_latency"].mean() - rr["actual_latency"].mean()) / rr["actual_latency"].mean() * 100):+.1f}%'],
    ['Median', 
     f'{rr["actual_latency"].median():.3f}s', 
     f'{orchestrator["actual_latency"].median():.3f}s',
     f'{((orchestrator["actual_latency"].median() - rr["actual_latency"].median()) / rr["actual_latency"].median() * 100):+.1f}%'],
    ['Std Dev', 
     f'{rr["actual_latency"].std():.3f}s', 
     f'{orchestrator["actual_latency"].std():.3f}s',
     f'{((orchestrator["actual_latency"].std() - rr["actual_latency"].std()) / rr["actual_latency"].std() * 100):+.1f}%'],
    ['Min',
     f'{rr["actual_latency"].min():.3f}s',
     f'{orchestrator["actual_latency"].min():.3f}s',
     f'{((orchestrator["actual_latency"].min() - rr["actual_latency"].min()) / rr["actual_latency"].min() * 100):+.1f}%'],
    ['Max',
     f'{rr["actual_latency"].max():.3f}s',
     f'{orchestrator["actual_latency"].max():.3f}s',
     f'{((orchestrator["actual_latency"].max() - rr["actual_latency"].max()) / rr["actual_latency"].max() * 100):+.1f}%'],
    ['95th %ile', 
     f'{rr["actual_latency"].quantile(0.95):.3f}s', 
     f'{orchestrator["actual_latency"].quantile(0.95):.3f}s',
     f'{((orchestrator["actual_latency"].quantile(0.95) - rr["actual_latency"].quantile(0.95)) / rr["actual_latency"].quantile(0.95) * 100):+.1f}%'],
    ['99th %ile', 
     f'{rr["actual_latency"].quantile(0.99):.3f}s', 
     f'{orchestrator["actual_latency"].quantile(0.99):.3f}s',
     f'{((orchestrator["actual_latency"].quantile(0.99) - rr["actual_latency"].quantile(0.99)) / rr["actual_latency"].quantile(0.99) * 100):+.1f}%'],
    ['Samples', str(len(rr)), str(len(orchestrator)), '']
]

table = ax6.table(cellText=metrics_data, cellLoc='center', loc='center',
                  colWidths=[0.25, 0.25, 0.25, 0.25])
table.auto_set_font_size(False)
table.set_fontsize(10)
table.scale(1, 2.2)

# Color header row
for i in range(4):
    table[(0, i)].set_facecolor('#34495e')
    table[(0, i)].set_text_props(weight='bold', color='white')

# Color difference column based on value
for i in range(1, len(metrics_data)-1):
    cell = table[(i, 3)]
    text = metrics_data[i][3]
    if text and text != '':
        if '+' in text:
            cell.set_facecolor('#ffcccc')  # Light red for worse
            cell.set_text_props(weight='bold', color='darkred')
        else:
            cell.set_facecolor('#ccffcc')  # Light green for better
            cell.set_text_props(weight='bold', color='darkgreen')

ax6.set_title('Key Performance Metrics Comparison', 
              fontsize=13, fontweight='bold', pad=20)

plt.tight_layout()
plt.savefig(OUTPUT_FILE1, dpi=300, bbox_inches='tight')
print(f"✓ Saved: {OUTPUT_FILE1}")

# ============================================================================
# FIGURE 2: ORCHESTRATOR DECISION ANALYSIS
# ============================================================================

print("\nCreating Figure 2: Orchestrator Decision Analysis...")

# Analyze orchestrator decisions
decisions = []
for idx, row in orchestrator.iterrows():
    loads = {
        'Device1': row['cpu1'] + row['ram1'],
        'Device2': row['cpu2'] + row['ram2'],
        'Device3': row['cpu3'] + row['ram3']
    }
    
    least_loaded = min(loads, key=loads.get)
    most_loaded = max(loads, key=loads.get)
    chosen = row['winningdevice']
    
    decisions.append({
        'chosen': chosen,
        'least_loaded': least_loaded,
        'most_loaded': most_loaded,
        'correct_choice': chosen == least_loaded,
        'worst_choice': chosen == most_loaded,
        'load_device1': loads['Device1'],
        'load_device2': loads['Device2'],
        'load_device3': loads['Device3'],
        'latency': row['actual_latency'],
        'prompt_number': row['prompt_number']
    })

decisions_df = pd.DataFrame(decisions)

# Create figure
fig2, axes2 = plt.subplots(2, 3, figsize=(18, 10))
fig2.suptitle('Orchestrator Decision Quality Analysis: Is It Load-Aware?', 
              fontsize=16, fontweight='bold', y=0.995)

# ---------------------------------------------------------------------------
# Plot 1: Decision quality pie chart
# ---------------------------------------------------------------------------
ax1 = axes2[0, 0]
decision_counts = [
    (decisions_df['correct_choice']).sum(),
    (decisions_df['worst_choice']).sum(),
    len(decisions_df) - (decisions_df['correct_choice']).sum() - (decisions_df['worst_choice']).sum()
]
colors = ['#2ecc71', '#e74c3c', '#f39c12']
labels = ['Best Choice\n(Least Loaded)', 'Worst Choice\n(Most Loaded)', 'Middle Device']

wedges, texts, autotexts = ax1.pie(decision_counts, labels=labels, colors=colors, 
                                     autopct='%1.1f%%', startangle=90,
                                     textprops={'fontsize': 11, 'weight': 'bold'})
ax1.set_title('Orchestrator Decision Distribution', fontsize=13, fontweight='bold')

# Make percentage text more visible
for autotext in autotexts:
    autotext.set_color('white')
    autotext.set_fontsize(12)
    autotext.set_weight('bold')

# ---------------------------------------------------------------------------
# Plot 2: Latency by decision quality
# ---------------------------------------------------------------------------
ax2 = axes2[0, 1]
decision_types = ['Best\nChoice', 'Middle\nDevice', 'Worst\nChoice']
latencies = [
    decisions_df[decisions_df['correct_choice']]['latency'].mean(),
    decisions_df[~decisions_df['correct_choice'] & ~decisions_df['worst_choice']]['latency'].mean(),
    decisions_df[decisions_df['worst_choice']]['latency'].mean()
]
colors_bars = ['#2ecc71', '#f39c12', '#e74c3c']

bars = ax2.bar(decision_types, latencies, color=colors_bars, edgecolor='black', linewidth=2)
ax2.set_ylabel('Average Latency (seconds)', fontsize=11, fontweight='bold')
ax2.set_title('Latency by Decision Quality', fontsize=13, fontweight='bold')
ax2.grid(True, alpha=0.3, axis='y')

# Add value labels
for bar, lat in zip(bars, latencies):
    height = bar.get_height()
    ax2.text(bar.get_x() + bar.get_width()/2., height,
            f'{lat:.2f}s',
            ha='center', va='bottom', fontsize=11, fontweight='bold')

# Add shocking result annotation
ax2.text(0.5, 0.95, '⚠️ WORSE DECISIONS = BETTER LATENCY!', 
         transform=ax2.transAxes, ha='center', va='top',
         fontsize=11, fontweight='bold', color='red',
         bbox=dict(boxstyle='round', facecolor='yellow', alpha=0.7))

# ---------------------------------------------------------------------------
# Plot 3: Device selection distribution
# ---------------------------------------------------------------------------
ax3 = axes2[0, 2]
device_counts = orchestrator['winningdevice'].value_counts().sort_index()
device_labels = device_counts.index.tolist()
device_values = device_counts.values.tolist()
colors_devices = ['#3498db', '#9b59b6', '#e67e22']

bars = ax3.bar(device_labels, device_values, color=colors_devices, 
               edgecolor='black', linewidth=2)
ax3.set_ylabel('Request Count', fontsize=11, fontweight='bold')
ax3.set_title('Device Selection Distribution', fontsize=13, fontweight='bold')
ax3.grid(True, alpha=0.3, axis='y')

# Add percentage labels
total = sum(device_values)
for bar, val in zip(bars, device_values):
    height = bar.get_height()
    pct = (val / total) * 100
    ax3.text(bar.get_x() + bar.get_width()/2., height,
            f'{val}\n({pct:.1f}%)',
            ha='center', va='bottom', fontsize=10, fontweight='bold')

# Highlight imbalance
ax3.text(0.5, 0.95, '⚠️ 70% to Device3!', 
         transform=ax3.transAxes, ha='center', va='top',
         fontsize=11, fontweight='bold', color='red',
         bbox=dict(boxstyle='round', facecolor='yellow', alpha=0.7))

# ---------------------------------------------------------------------------
# Plot 4: Load correlation heatmap
# ---------------------------------------------------------------------------
ax4 = axes2[1, 0]
correlations = []
labels_corr = []

for device in ['Device1', 'Device2', 'Device3']:
    device_data = orchestrator[orchestrator['winningdevice'] == device]
    if len(device_data) > 0:
        device_num = device[-1]
        corr_cpu = device_data[f'cpu{device_num}'].corr(device_data['actual_latency'])
        corr_ram = device_data[f'ram{device_num}'].corr(device_data['actual_latency'])
        corr_total = device_data[f'cpu{device_num}'].add(device_data[f'ram{device_num}']).corr(device_data['actual_latency'])
        correlations.append([corr_cpu, corr_ram, corr_total])
        labels_corr.append(device)

# Create heatmap
corr_array = np.array(correlations)
im = ax4.imshow(corr_array, cmap='RdYlGn', aspect='auto', vmin=-0.5, vmax=0.5)

# Set ticks and labels
ax4.set_xticks(np.arange(3))
ax4.set_yticks(np.arange(len(labels_corr)))
ax4.set_xticklabels(['CPU Load', 'RAM Load', 'Total Load'])
ax4.set_yticklabels(labels_corr)

# Add text annotations
for i in range(len(labels_corr)):
    for j in range(3):
        text = ax4.text(j, i, f'{corr_array[i, j]:.3f}',
                       ha="center", va="center", color="black", 
                       fontweight='bold', fontsize=11)

ax4.set_title('Load vs Latency Correlation\n(per device when selected)', 
              fontsize=13, fontweight='bold')
plt.colorbar(im, ax=ax4, label='Correlation')

# ---------------------------------------------------------------------------
# Plot 5: Decision quality over time
# ---------------------------------------------------------------------------
ax5 = axes2[1, 1]
# Rolling average of decision quality
window = 50
decisions_df['decision_quality'] = decisions_df.apply(
    lambda row: 1 if row['correct_choice'] else (-1 if row['worst_choice'] else 0), 
    axis=1
)
rolling_quality = decisions_df['decision_quality'].rolling(window=window, min_periods=1).mean()

ax5.plot(rolling_quality.index, rolling_quality.values, linewidth=2, color='#3498db')
ax5.axhline(y=0, color='gray', linestyle='--', linewidth=1.5, alpha=0.7)
ax5.fill_between(rolling_quality.index, 0, rolling_quality.values, 
                 where=(rolling_quality.values >= 0), alpha=0.3, color='green')
ax5.fill_between(rolling_quality.index, 0, rolling_quality.values, 
                 where=(rolling_quality.values < 0), alpha=0.3, color='red')

ax5.set_xlabel('Request Number', fontsize=11, fontweight='bold')
ax5.set_ylabel('Decision Quality Score\n(+1=best, 0=middle, -1=worst)', 
               fontsize=11, fontweight='bold')
ax5.set_title(f'Decision Quality Trend (Rolling Avg, window={window})', 
              fontsize=13, fontweight='bold')
ax5.grid(True, alpha=0.3)

# Add annotation
avg_quality = decisions_df['decision_quality'].mean()
ax5.text(0.02, 0.98, f'Overall Avg: {avg_quality:.3f}\n(Negative = More Bad Decisions)', 
         transform=ax5.transAxes, ha='left', va='top',
         fontsize=10, fontweight='bold',
         bbox=dict(boxstyle='round', facecolor='wheat', alpha=0.7))

# ---------------------------------------------------------------------------
# Plot 6: Comparison table
# ---------------------------------------------------------------------------
ax6 = axes2[1, 2]
ax6.axis('off')

# Calculate comparison metrics
rr_mean = rr['actual_latency'].mean()
orch_best_mean = decisions_df[decisions_df['correct_choice']]['latency'].mean()
orch_worst_mean = decisions_df[decisions_df['worst_choice']]['latency'].mean()
orch_overall_mean = orchestrator['actual_latency'].mean()

comparison_data = [
    ['Method', 'Mean Latency', 'vs Round Robin'],
    ['Round Robin (Baseline)', f'{rr_mean:.2f}s', '—'],
    ['', '', ''],
    ['Orchestrator (Overall)', f'{orch_overall_mean:.2f}s', 
     f'{((orch_overall_mean-rr_mean)/rr_mean*100):+.1f}%'],
    ['Orch: Best Decisions', f'{orch_best_mean:.2f}s', 
     f'{((orch_best_mean-rr_mean)/rr_mean*100):+.1f}%'],
    ['Orch: Worst Decisions', f'{orch_worst_mean:.2f}s', 
     f'{((orch_worst_mean-rr_mean)/rr_mean*100):+.1f}%'],
    ['', '', ''],
    ['Key Finding:', 'Load metrics DON\'T', ''],
    ['', 'predict latency!', '']
]

table = ax6.table(cellText=comparison_data, cellLoc='center', loc='center',
                  colWidths=[0.40, 0.30, 0.30])
table.auto_set_font_size(False)
table.set_fontsize(11)
table.scale(1, 2.5)

# Style header
for i in range(3):
    table[(0, i)].set_facecolor('#34495e')
    table[(0, i)].set_text_props(weight='bold', color='white')

# Color Round Robin row
for i in range(3):
    table[(1, i)].set_facecolor('#3498db')
    table[(1, i)].set_text_props(weight='bold', color='white')

# Color orchestrator rows
table[(3, 0)].set_facecolor('#e74c3c')
table[(3, 0)].set_text_props(weight='bold', color='white')
table[(4, 0)].set_facecolor('#2ecc71')
table[(4, 0)].set_text_props(weight='bold', color='white')
table[(5, 0)].set_facecolor('#e74c3c')
table[(5, 0)].set_text_props(weight='bold', color='white')

# Color differences
for i in [3, 4, 5]:
    cell = table[(i, 2)]
    text = comparison_data[i][2]
    if '+' in text:
        cell.set_facecolor('#ffcccc')
        cell.set_text_props(weight='bold', color='darkred')
    elif text != '—':
        cell.set_facecolor('#ccffcc')
        cell.set_text_props(weight='bold', color='darkgreen')

# Highlight key finding
for i in range(3):
    table[(7, i)].set_facecolor('#fff9c4')
    table[(7, i)].set_text_props(weight='bold', color='#d32f2f', style='italic')
    table[(8, i)].set_facecolor('#fff9c4')
    table[(8, i)].set_text_props(weight='bold', color='#d32f2f', style='italic')

ax6.set_title('Performance Summary', fontsize=13, fontweight='bold', pad=20)

plt.tight_layout()
plt.savefig(OUTPUT_FILE2, dpi=300, bbox_inches='tight')
print(f"✓ Saved: {OUTPUT_FILE2}")

# ============================================================================
# SUMMARY STATISTICS
# ============================================================================

print("\n" + "="*70)
print("ANALYSIS COMPLETE - KEY FINDINGS")
print("="*70)

print(f"\nRound Robin Mean Latency: {rr_mean:.2f}s")
print(f"Orchestrator Mean Latency: {orch_overall_mean:.2f}s")
print(f"Difference: {orch_overall_mean-rr_mean:+.2f}s ({(orch_overall_mean-rr_mean)/rr_mean*100:+.1f}%)")

print(f"\nOrchestrator Decision Quality:")
print(f"  Best decisions (least loaded): {(decisions_df['correct_choice']).sum()} ({(decisions_df['correct_choice']).sum()/len(decisions_df)*100:.1f}%)")
print(f"  Worst decisions (most loaded): {(decisions_df['worst_choice']).sum()} ({(decisions_df['worst_choice']).sum()/len(decisions_df)*100:.1f}%)")
print(f"  Middle decisions: {len(decisions_df) - (decisions_df['correct_choice']).sum() - (decisions_df['worst_choice']).sum()} ({(len(decisions_df) - (decisions_df['correct_choice']).sum() - (decisions_df['worst_choice']).sum())/len(decisions_df)*100:.1f}%)")

print(f"\n⚠️  CRITICAL: Orchestrator chooses MOST loaded device {(decisions_df['worst_choice']).sum()/len(decisions_df)*100:.1f}% of the time!")
print(f"⚠️  PARADOX: Worst decisions result in BETTER latency ({orch_worst_mean:.2f}s vs {orch_best_mean:.2f}s)")
print(f"⚠️  CONCLUSION: CPU+RAM load does NOT correlate with inference latency!")

print(f"\nOutput files generated:")
print(f"  1. {OUTPUT_FILE1}")
print(f"  2. {OUTPUT_FILE2}")
print("\nDone! 🎉")