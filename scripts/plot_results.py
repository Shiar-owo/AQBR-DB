#!/usr/bin/env python3
import sys
import os
import argparse
import pandas as pd
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from math import pi

PLOTS_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "plots")
os.makedirs(PLOTS_DIR, exist_ok=True)

ALGO_COLORS = {
    "fifo":  "#e41a1c",
    "lru":   "#377eb8",
    "clock": "#4daf4a",
    "aqbr":  "#984ea3",
}
ALGO_MARKERS = {
    "fifo":  "s",
    "lru":   "o",
    "clock": "^",
    "aqbr":  "D",
}
WORKLOADS = ["seq", "rep", "mix", "rand"]
WORKLOAD_LABELS = {
    "seq":  "Sequential",
    "rep":  "Repeated",
    "mix":  "Mixed",
    "rand": "Random",
}
BUFFER_SIZES = [50, 100, 200, 500]


def load_data(path):
    df = pd.read_csv(path)
    df["algo"] = df["algo"].str.strip().str.lower()
    df["workload"] = df["workload"].str.strip().str.lower()
    return df


def avg_per_config(df):
    group_cols = ["algo", "workload", "buffer_size"]
    numeric = ["hit_rate", "misses", "reads", "replacements", "time_us"]
    return df.groupby(group_cols)[numeric].mean().reset_index()


def plot_metric_vs_buffer(avg_df, metric, ylabel, filename):
    fig, axes = plt.subplots(2, 2, figsize=(12, 9))
    fig.suptitle(f"{ylabel} vs Buffer Size", fontsize=14, fontweight="bold")

    for ax, wl in zip(axes.flat, WORKLOADS):
        subset = avg_df[avg_df["workload"] == wl]
        for algo in ["fifo", "lru", "clock", "aqbr"]:
            data = subset[subset["algo"] == algo].sort_values("buffer_size")
            ax.plot(data["buffer_size"], data[metric],
                    marker=ALGO_MARKERS[algo], color=ALGO_COLORS[algo],
                    label=algo.upper(), linewidth=1.8, markersize=6)
        ax.set_title(WORKLOAD_LABELS[wl])
        ax.set_xlabel("Buffer Size (pages)")
        ax.set_ylabel(ylabel)
        ax.grid(True, linestyle=":", alpha=0.6)
        ax.legend(fontsize=8)

    plt.tight_layout(rect=[0, 0, 1, 0.96])
    path = os.path.join(PLOTS_DIR, filename)
    fig.savefig(path, dpi=150)
    plt.close(fig)
    print(f"  saved {path}")


def plot_radar(avg_df):
    fig, ax = plt.subplots(figsize=(8, 8), subplot_kw=dict(polar=True))
    fig.suptitle("AQBR vs Baselines — Aggregated Metrics", fontsize=14, fontweight="bold")

    categories = ["Hit Rate", "Misses\n(inverted)", "Reads\n(inverted)", "Replacements\n(inverted)", "Time\n(inverted)"]
    N = len(categories)
    angles = [n / float(N) * 2 * pi for n in range(N)]
    angles += angles[:1]

    # Aggregate across all workloads and buffer sizes
    for algo in ["fifo", "lru", "clock", "aqbr"]:
        data = avg_df[avg_df["algo"] == algo]
        hit_rate = data["hit_rate"].mean()
        misses = 1.0 - data["misses"] / data["misses"].max()
        reads = 1.0 - data["reads"] / data["reads"].max()
        repl = 1.0 - data["replacements"] / data["replacements"].max()
        time_val = 1.0 - data["time_us"] / data["time_us"].max()

        values = [
            hit_rate,
            misses.mean(),
            reads.mean(),
            repl.mean(),
            time_val.mean(),
        ]
        values += values[:1]

        ax.plot(angles, values, marker="o", color=ALGO_COLORS[algo],
                label=algo.upper(), linewidth=2, markersize=5)
        ax.fill(angles, values, color=ALGO_COLORS[algo], alpha=0.08)

    ax.set_xticks(angles[:-1])
    ax.set_xticklabels(categories, fontsize=9)
    ax.set_yticks([0.25, 0.5, 0.75, 1.0])
    ax.set_yticklabels(["0.25", "0.50", "0.75", "1.00"], fontsize=8)
    ax.legend(loc="upper right", bbox_to_anchor=(1.25, 1.1))

    path = os.path.join(PLOTS_DIR, "radar_comparison.png")
    fig.savefig(path, dpi=150, bbox_inches="tight")
    plt.close(fig)
    print(f"  saved {path}")


def main():
    parser = argparse.ArgumentParser(description="Generate AQBR benchmark plots")
    parser.add_argument("input", nargs="?", default="data/bench_aqbr_results.csv",
                        help="Path to CSV (default: data/bench_aqbr_results.csv)")
    args = parser.parse_args()

    if not os.path.exists(args.input):
        print(f"Error: {args.input} not found", file=sys.stderr)
        sys.exit(1)

    print(f"Reading {args.input} ...")
    df = load_data(args.input)
    avg_df = avg_per_config(df)
    print(f"  {len(df)} rows -> {len(avg_df)} averaged configs")

    print("Generating plots ...")
    plot_metric_vs_buffer(avg_df, "hit_rate", "Hit Rate", "hit_rate_vs_buffer.png")
    plot_metric_vs_buffer(avg_df, "reads", "Disk Reads", "reads_vs_buffer.png")
    plot_metric_vs_buffer(avg_df, "time_us", "Execution Time (us)", "time_vs_buffer.png")
    plot_radar(avg_df)

    print(f"\nAll plots saved to {PLOTS_DIR}/")


if __name__ == "__main__":
    main()
