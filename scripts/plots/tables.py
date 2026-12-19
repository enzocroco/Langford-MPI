#!/usr/bin/env python3
"""Generates LaTeX tables (booktabs) and numeric macros from summary.csv.

The report \\input{}s these files, so every number it prints comes from the
measurements, never from a copy by hand.

Outputs in figures/<machine>/:
  tab_seq.tex      sequential times and visited nodes per version and n
  tab_omp.tex      OpenMP strategies at the largest thread count
  tab_mpi.tex      MPI strategies per process count
  values.tex       \\newcommand macros for numbers quoted in the text

Usage: python3 scripts/plots/tables.py --machine romeo
"""

from __future__ import annotations

import argparse
import re
import math
from pathlib import Path

import pandas as pd

ROOT = Path(__file__).resolve().parents[2]
ALGOS = ["v0", "v1", "v2", "v3", "v4", "godfrey_ref", "godfrey"]
ALGO_TEX = {"v0": "v0", "v1": "v1", "v2": "v2", "v3": "v3", "v4": "v4",
            "godfrey_ref": "Godfrey réf.", "godfrey": "Godfrey opt."}
STRAT_TEX = {"static": "static", "cyclic": "cyclique", "dynamic": "dynamic", "guided": "guided",
             "tasks": "tâches", "block": "blocs", "master": "maître", "rma": "RMA"}


def fmt_time(t: float) -> str:
    if t is None or (isinstance(t, float) and math.isnan(t)):
        return "--"
    if t >= 100:
        return f"\\num{{{t:.0f}}}"
    if t >= 1:
        return f"\\num{{{t:.2f}}}"
    if t >= 1e-3:
        return f"\\num{{{t * 1e3:.2f}}}\\,m"
    return f"\\num{{{t * 1e6:.1f}}}\\,\\textmu"


def fmt_int(v: float) -> str:
    return "--" if v is None or (isinstance(v, float) and math.isnan(v)) else f"\\num{{{int(v)}}}"


def macro_name(*parts: str) -> str:
    """LaTeX macro names may only contain letters: digits are spelled out."""
    words = {"0": "Zero", "1": "One", "2": "Two", "3": "Three", "4": "Four", "5": "Five",
             "6": "Six", "7": "Seven", "8": "Eight", "9": "Nine"}
    name = "".join(p[:1].upper() + p[1:] for p in parts)
    return "".join(words.get(c, c) for c in name if c.isalnum())


class Tables:
    def __init__(self, s: pd.DataFrame, out: Path):
        self.s = s
        self.out = out
        self.macros: dict[str, str] = {}
        out.mkdir(parents=True, exist_ok=True)

    def sel(self, **kw) -> pd.DataFrame:
        df = self.s
        for k, v in kw.items():
            df = df[df[k] == v]
        return df

    def write(self, name: str, text: str) -> None:
        (self.out / name).write_text(text, encoding="utf-8")

    def seq(self) -> None:
        df = self.sel(impl="seq")
        if df.empty:
            return
        ns = sorted(df["n"].unique())
        lines = [
            "\\begin{tabular}{l" + "r" * len(ns) + "}", "\\toprule",
            "Version & " + " & ".join(f"$n={n}$" for n in ns) + " \\\\", "\\midrule",
        ]
        for a in ALGOS:
            row = []
            for n in ns:
                d = df[(df["algo"] == a) & (df["n"] == n)]
                row.append(fmt_time(float(d["median"].iloc[0])) if len(d) else "--")
            if any(r != "--" for r in row):
                lines.append(f"{ALGO_TEX[a]} & " + " & ".join(row) + " \\\\")
        lines += ["\\bottomrule", "\\end{tabular}", ""]
        self.write("tab_seq_time.tex", "\n".join(lines))

        nodes = df.dropna(subset=["visited_nodes"])
        nodes = nodes[nodes["algo"].str.startswith("v")]
        if not nodes.empty:
            nn = sorted(nodes["n"].unique())
            lines = ["\\begin{tabular}{l" + "r" * len(nn) + "}", "\\toprule",
                     "Version & " + " & ".join(f"$n={n}$" for n in nn) + " \\\\", "\\midrule"]
            for a in ["v0", "v1", "v2", "v3", "v4"]:
                row = []
                for n in nn:
                    d = nodes[(nodes["algo"] == a) & (nodes["n"] == n)]
                    row.append(fmt_int(float(d["visited_nodes"].iloc[0])) if len(d) else "--")
                lines.append(f"{a} & " + " & ".join(row) + " \\\\")
            lines += ["\\bottomrule", "\\end{tabular}", ""]
            self.write("tab_seq_nodes.tex", "\n".join(lines))

        for a in ALGOS:
            for n in ns:
                d = df[(df["algo"] == a) & (df["n"] == n)]
                if len(d):
                    t = float(d["median"].iloc[0])
                    self.macros[macro_name("t", a, "n", str(n))] = f"{t:.3g}"
                    self.macros[macro_name("cv", a, "n", str(n))] = f"{100 * float(d['cv'].iloc[0]):.1f}"
                    v0 = df[(df["algo"] == "v0") & (df["n"] == n)]
                    if len(v0):
                        self.macros[macro_name("speedup", a, "n", str(n))] = f"{float(v0['median'].iloc[0]) / t:.0f}"
                    nodes_v = d["visited_nodes"].iloc[0]
                    if not pd.isna(nodes_v):
                        self.macros[macro_name("nodes", a, "n", str(n))] = f"\\num{{{int(nodes_v)}}}"

    def omp(self) -> None:
        df = self.sel(impl="omp", algo="v3")
        df = df[~df["strategy"].str.contains("@") & (df["chunk"] == 1)]
        if df.empty:
            return
        n = int(df["n"].max())
        depth = int(df[df["n"] == n]["depth"].mode().iloc[0])
        df = df[(df["n"] == n) & (df["depth"] == depth)]
        t = int(df["threads"].max())
        df = df[df["threads"] == t]
        ref = self.sel(impl="seq", algo="v3", n=n)
        tref = float(ref["median"].iloc[0]) if len(ref) else None
        lines = ["\\begin{tabular}{lrrrr}", "\\toprule",
                 "Stratégie & temps (s) & CV (\\%) & accélération & déséquilibre \\\\", "\\midrule"]
        for s in ["static", "cyclic", "dynamic", "guided", "tasks"]:
            d = df[df["strategy"] == s]
            if d.empty:
                continue
            r = d.iloc[0]
            sp = f"\\num{{{tref / r['median']:.2f}}}" if tref else "--"
            lines.append(f"{STRAT_TEX[s]} & \\num{{{r['median']:.3f}}} & \\num{{{100 * r['cv']:.1f}}} & {sp} & "
                         f"\\num{{{r['imbalance']:.3f}}} \\\\")
            self.macros[macro_name("ompT", s)] = f"{r['median']:.3g}"
            self.macros[macro_name("ompImb", s)] = f"{r['imbalance']:.2f}"
            if tref:
                self.macros[macro_name("ompS", s)] = f"{tref / r['median']:.2f}"
        lines += ["\\bottomrule", "\\end{tabular}", ""]
        self.write("tab_omp.tex", "\n".join(lines))
        self.macros["ompN"] = str(n)
        self.macros["ompThreads"] = str(t)
        self.macros["ompDepth"] = str(depth)

    def mpi(self) -> None:
        df = self.sel(impl="mpi", algo="v3")
        df = df[~df["strategy"].str.contains("@")]
        if df.empty:
            return
        n = int(df["n"].max())
        df = df[df["n"] == n]
        procs = sorted(df["procs"].unique())
        lines = ["\\begin{tabular}{l" + "rr" * len(procs) + "}", "\\toprule",
                 " & " + " & ".join(f"\\multicolumn{{2}}{{c}}{{$P={p}$}}" for p in procs) + " \\\\",
                 " ".join(f"\\cmidrule(lr){{{2 + 2 * i}-{3 + 2 * i}}}" for i in range(len(procs))),
                 "Stratégie" + " & temps (s) & déséq." * len(procs) + " \\\\", "\\midrule"]
        for s in ["block", "cyclic", "master", "rma"]:
            row = []
            for p in procs:
                d = df[(df["strategy"] == s) & (df["procs"] == p)]
                if d.empty:
                    row += ["--", "--"]
                else:
                    r = d.iloc[0]
                    row += [f"\\num{{{r['median']:.3f}}}", f"\\num{{{r['imbalance']:.2f}}}"]
                    self.macros[macro_name("mpiT", s, "p", str(p))] = f"{r['median']:.3g}"
                    self.macros[macro_name("mpiImb", s, "p", str(p))] = f"{r['imbalance']:.2f}"
            lines.append(f"{STRAT_TEX[s]} & " + " & ".join(row) + " \\\\")
        lines += ["\\bottomrule", "\\end{tabular}", ""]
        self.write("tab_mpi.tex", "\n".join(lines))
        self.macros["mpiN"] = str(n)

    def scalars(self) -> None:
        s = self.s
        self.macros["nConfigs"] = str(len(s))
        self.macros["nRuns"] = str(int(s["reps"].sum()))
        self.macros["medianCV"] = f"{100 * s['cv'].median():.1f}"
        long = s[s["median"] > 0.05]
        self.macros["medianCVlong"] = f"{100 * long['cv'].median():.1f}" if len(long) else "--"
        self.macros["maxCVlong"] = f"{100 * long['cv'].max():.1f}" if len(long) else "--"
        for impl in ["omp", "mpi", "hybrid"]:
            for algo in ["v3", "godfrey"]:
                d = self.sel(impl=impl, algo=algo)
                d = d[~d["strategy"].isin(["weak"])]
                for n in d["n"].unique():
                    ref = self.sel(impl="seq", algo=algo, n=int(n))
                    if ref.empty:
                        continue
                    best = d[d["n"] == n].sort_values("median").iloc[0]
                    sp = float(ref["median"].iloc[0]) / best["median"]
                    self.macros[macro_name("best", impl, algo, "n", str(int(n)))] = f"{sp:.2f}"
                    self.macros[macro_name("bestCores", impl, algo, "n", str(int(n)))] = str(int(best["cores"]))
        w = self.sel(impl="mpi", algo="godfrey", strategy="weak").sort_values("procs")
        if len(w) >= 2:
            t1 = float(w["median"].iloc[0])
            last = w.iloc[-1]
            self.macros["weakProcs"] = str(int(last["procs"]))
            self.macros["weakEff"] = f"{t1 / last['median']:.2f}"

    def finish(self) -> None:
        body = ["% Generated by scripts/plots/tables.py -- do not edit."]
        for k, v in sorted(self.macros.items()):
            sv = str(v)
            if re.fullmatch(r"-?[0-9.]+(e-?[0-9]+)?", sv):
                sv = f"\\num{{{sv}}}"  # French decimal comma via siunitx
            body.append(f"\\newcommand{{\\val{k}}}{{{sv}}}")
        self.write("values.tex", "\n".join(body) + "\n")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--summary", type=Path, default=ROOT / "results" / "processed" / "summary.csv")
    ap.add_argument("--machine", required=True)
    ap.add_argument("--out", type=Path, default=None)
    args = ap.parse_args()
    s = pd.read_csv(args.summary)
    s = s[s["machine"] == args.machine]
    if s.empty:
        raise SystemExit(f"no data for machine {args.machine!r}")
    t = Tables(s, args.out or ROOT / "figures" / args.machine)
    t.seq()
    t.omp()
    t.mpi()
    t.scalars()
    t.finish()
    print(f"{len(t.macros)} values and tables written to {t.out}")


if __name__ == "__main__":
    main()
