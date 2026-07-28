#!/usr/bin/env python3
"""Aggregate AqbrDB benchmark CSV data into summary tables for reports.

Generates only the essential CSVs needed by Guia_Informe.md and Guia_Articulo.md:
  - aqbr_summary.csv       averaged over 10 reps
  - aqbr_overall.csv       global average per algorithm
  - aqbr_hit_rate_buf100.csv  matrix for buffer=100 (default)
  - aqbr_time_buf100.csv      time matrix for buffer=100
"""

import pandas as pd
import os

RAW_CSV = "results/aqbr_raw.csv"
OUT_DIR = "results"

def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    df = pd.read_csv(RAW_CSV)
    n_raw = len(df)
    print(f"Loaded {n_raw} rows from {RAW_CSV}")

    group_cols = ["algo", "workload", "buffer_size"]

    # 1. Summary averaged over 10 repetitions
    summary = df.groupby(group_cols).agg(
        hit_rate=("hit_rate", "mean"),
        time_us=("time_us", "mean"),
        misses=("misses", "mean"),
        reads=("reads", "mean"),
        replacements=("replacements", "mean"),
    ).reset_index()

    std = df.groupby(group_cols)[["hit_rate", "time_us"]].std().rename(
        columns={"hit_rate": "hit_rate_std", "time_us": "time_us_std"}
    )
    summary = summary.merge(std, on=group_cols)

    summary = summary.round({
        "hit_rate": 4, "hit_rate_std": 4, "time_us": 1, "time_us_std": 1,
        "misses": 1, "reads": 1, "replacements": 1
    })
    summary.to_csv(f"{OUT_DIR}/aqbr_summary.csv", index=False)
    print(f"Wrote {OUT_DIR}/aqbr_summary.csv ({len(summary)} rows)")

    # 2. Hit rate matrix for buffer=100 (default in documents)
    sub = summary[summary["buffer_size"] == 100]
    pivot = sub.pivot_table(index="algo", columns="workload", values="hit_rate", aggfunc="first")
    pivot.to_csv(f"{OUT_DIR}/aqbr_hit_rate_buf100.csv")
    print(f"Wrote {OUT_DIR}/aqbr_hit_rate_buf100.csv")

    # 3. Time matrix for buffer=100
    pivot_t = sub.pivot_table(index="algo", columns="workload", values="time_us", aggfunc="first")
    pivot_t.to_csv(f"{OUT_DIR}/aqbr_time_buf100.csv")
    print(f"Wrote {OUT_DIR}/aqbr_time_buf100.csv")

    # 4. Overall average per algorithm
    overall = summary.groupby("algo").agg(
        avg_hit_rate=("hit_rate", "mean"),
        avg_time_us=("time_us", "mean"),
        avg_reads=("reads", "mean"),
    ).reset_index().round({"avg_hit_rate": 4, "avg_time_us": 1, "avg_reads": 1})
    overall.to_csv(f"{OUT_DIR}/aqbr_overall.csv", index=False)
    print(f"Wrote {OUT_DIR}/aqbr_overall.csv")

    print(f"\nDone. {n_raw} raw rows -> 4 derived CSV files in {OUT_DIR}/")


if __name__ == "__main__":
    main()
