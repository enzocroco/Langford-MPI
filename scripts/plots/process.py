#!/usr/bin/env python3
"""Aggregates the raw benchmark CSV files.

Reads every results/raw/*.csv, checks that all counts are valid and writes
  results/processed/all_runs.csv   every repetition, all campaigns
  results/processed/summary.csv    one line per configuration with the
                                   median, quartiles, min, max, mean, standard
                                   deviation and coefficient of variation

Usage: python3 scripts/plots/process.py [--raw results/raw] [--out results/processed]
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import pandas as pd

ROOT = Path(__file__).resolve().parents[2]
KEYS = ["machine", "impl", "algo", "strategy", "n", "procs", "threads", "depth", "chunk"]


def load_raw(raw_dir: Path) -> pd.DataFrame:
    frames = []
    for path in sorted(raw_dir.glob("*.csv")):
        df = pd.read_csv(path, dtype={"expected": str})
        if df.empty:
            continue
        df["campaign"] = path.name.split("_")[0]
        df["source"] = path.name
        frames.append(df)
    if not frames:
        sys.exit(f"no CSV file in {raw_dir}")
    return pd.concat(frames, ignore_index=True)


def summarise(runs: pd.DataFrame) -> pd.DataFrame:
    timed = runs[runs["nodes"] == 0]  # node-counting runs are slower, not timings
    g = timed.groupby(KEYS, dropna=False)
    summary = g["time_s"].agg(
        reps="count",
        median="median",
        q1=lambda s: s.quantile(0.25),
        q3=lambda s: s.quantile(0.75),
        tmin="min",
        tmax="max",
        mean="mean",
        std="std",
    )
    summary["cv"] = summary["std"] / summary["mean"]
    summary["imbalance"] = g["imbalance"].median()
    summary["tasks"] = g["tasks"].max()
    summary["all_valid"] = g["valid"].min().astype(bool)
    summary["cores"] = summary.index.get_level_values("procs") * summary.index.get_level_values("threads")
    summary = summary.reset_index()

    nodes = (
        runs[runs["nodes"] > 0]
        .groupby(["machine", "algo", "n"])["nodes"]
        .max()
        .rename("visited_nodes")
        .reset_index()
    )
    seq = summary["impl"] == "seq"
    summary = summary.merge(nodes, on=["machine", "algo", "n"], how="left")
    summary.loc[~seq, "visited_nodes"] = pd.NA
    summary["visited_nodes"] = summary["visited_nodes"].astype("Int64")  # exact, not %.6g
    return summary.sort_values(KEYS).reset_index(drop=True)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--raw", type=Path, default=ROOT / "results" / "raw")
    ap.add_argument("--out", type=Path, default=ROOT / "results" / "processed")
    args = ap.parse_args()

    runs = load_raw(args.raw)
    invalid = runs[runs["valid"] != 1]
    if not invalid.empty:
        print("INVALID RESULTS (count differs from the reference):", file=sys.stderr)
        print(invalid.to_string(), file=sys.stderr)
        sys.exit(1)

    args.out.mkdir(parents=True, exist_ok=True)
    runs.to_csv(args.out / "all_runs.csv", index=False)
    summary = summarise(runs)
    summary.to_csv(args.out / "summary.csv", index=False, float_format="%.6g")
    print(f"{len(runs)} runs, {len(summary)} configurations, all counts valid")
    for machine, df in summary.groupby("machine"):
        print(f"  {machine}: {len(df)} configurations, median CV = {df['cv'].median():.3%}, "
              f"max CV = {df['cv'].max():.3%}")


if __name__ == "__main__":
    main()
