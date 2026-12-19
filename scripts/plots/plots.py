#!/usr/bin/env python3
"""Generates the report figures (vector PDF) from results/processed/summary.csv.

Every figure is drawn from measured data only; a figure whose data is missing
is skipped with a message. Error bars show the interquartile range of the
repetitions (median as the central value).

Usage: python3 scripts/plots/plots.py --machine romeo [--out figures/romeo]
"""

from __future__ import annotations

import argparse
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
import pandas as pd  # noqa: E402
from matplotlib.ticker import FuncFormatter, LogLocator, NullFormatter  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]

# One colour per entity, the same in every figure and document (validated
# categorical palette, light mode). Text stays in neutral inks.
ALGO_COLORS = {
    "v0": "#6a4ce2", "v1": "#ee7fac", "v2": "#f2a600", "v3": "#257de0",
    "v4": "#00b894", "godfrey_ref": "#ec4647", "godfrey": "#f47230",
}
ALGO_LABELS = {
    "v0": "v0 naïf", "v1": "v1 grandes valeurs d'abord", "v2": "v2 + symétrie",
    "v3": "v3 + masque 64 bits", "v4": "v4 par position",
    "godfrey_ref": "Godfrey (128 bits)", "godfrey": "Godfrey optimisé",
}
STRAT_COLORS = {
    "static": "#257de0", "block": "#257de0", "cyclic": "#00b894", "dynamic": "#f47230",
    "guided": "#f2a600", "tasks": "#ee7fac", "master": "#6a4ce2", "rma": "#008a17",
}
STRAT_LABELS = {
    "static": "static (blocs)", "block": "block (blocs)", "cyclic": "cyclique",
    "dynamic": "dynamic", "guided": "guided", "tasks": "tâches OpenMP",
    "master": "maître-travailleur", "rma": "compteur RMA",
}
INK, INK2, GRID = "#191919", "#666666", "#e3e3e3"
IDEAL = dict(color="#9c9c9c", linestyle="--", linewidth=1.2)


def setup_style() -> None:
    plt.rcParams.update({
        "font.family": "serif",
        "font.serif": ["Latin Modern Roman", "CMU Serif", "DejaVu Serif"],
        "mathtext.fontset": "cm",
        "font.size": 9,
        "axes.labelsize": 9,
        "axes.titlesize": 9.5,
        "legend.fontsize": 8,
        "xtick.labelsize": 8,
        "ytick.labelsize": 8,
        "axes.edgecolor": INK2,
        "axes.labelcolor": INK,
        "xtick.color": INK2,
        "ytick.color": INK2,
        "text.color": INK,
        "axes.grid": True,
        "grid.color": GRID,
        "grid.linewidth": 0.6,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "lines.linewidth": 1.8,
        "lines.markersize": 5,
        "legend.frameon": False,
        "pdf.fonttype": 42,
        "savefig.bbox": "tight",
        "savefig.pad_inches": 0.03,
    })


FULL = (6.3, 3.0)   # \textwidth of an A4 report
HALF = (3.1, 2.5)


class Figures:
    def __init__(self, summary: pd.DataFrame, out: Path, machine: str):
        self.s = summary
        self.out = out
        self.machine = machine
        out.mkdir(parents=True, exist_ok=True)
        self.made: list[str] = []

    # -- helpers -----------------------------------------------------------
    def sel(self, **kw) -> pd.DataFrame:
        df = self.s
        for k, v in kw.items():
            df = df[df[k].isin(v)] if isinstance(v, (list, tuple, set)) else df[df[k] == v]
        return df

    def save(self, fig, name: str) -> None:
        fig.savefig(self.out / f"{name}.pdf")
        plt.close(fig)
        self.made.append(name)

    @staticmethod
    def iqr(df: pd.DataFrame, scale: float = 1.0):
        return np.vstack([(df["median"] - df["q1"]) * scale, (df["q3"] - df["median"]) * scale])

    def seq_time(self, algo: str, n: int) -> float | None:
        df = self.sel(impl="seq", algo=algo, n=n)
        return float(df["median"].iloc[0]) if len(df) else None

    def note(self, ax, text: str) -> None:
        ax.text(0.99, 0.02, text, transform=ax.transAxes, ha="right", va="bottom", fontsize=7, color=INK2)

    @staticmethod
    def log2_cores(ax) -> None:
        ax.set_xscale("log", base=2)
        ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
        ax.xaxis.set_minor_formatter(NullFormatter())

    # -- sequential --------------------------------------------------------
    def seq_time_vs_n(self) -> None:
        df = self.sel(impl="seq")
        df = df[df["median"] > 0]
        if df.empty:
            return print("skip seq_time_vs_n: no data")
        fig, ax = plt.subplots(figsize=FULL)
        for algo in ALGO_COLORS:
            d = df[df["algo"] == algo].sort_values("n")
            if d.empty:
                continue
            ax.errorbar(d["n"], d["median"], yerr=self.iqr(d), marker="o", capsize=2,
                        color=ALGO_COLORS[algo], label=ALGO_LABELS[algo])
        ax.set_yscale("log")
        ax.set_xlabel("ordre $n$")
        ax.set_ylabel("temps d'exécution (s)")
        ax.set_xticks(sorted(df["n"].unique()))
        ax.legend(ncol=4, loc="upper center", bbox_to_anchor=(0.5, -0.18), fontsize=7.5)
        ax.set_title(f"médiane des répétitions, barres = écart interquartile ({self.machine})",
                     fontsize=7.5, color=INK2)
        self.save(fig, "seq_time_vs_n")

    def seq_ablation(self) -> None:
        n = 12
        df = self.sel(impl="seq", n=n)
        if df.empty:
            return print("skip seq_ablation: no data")
        order = [a for a in ALGO_COLORS if a in set(df["algo"])]
        d = df.set_index("algo").loc[order]
        nodes = d["visited_nodes"].astype(float)
        bt = [a for a in order if a.startswith("v") and not np.isnan(nodes.get(a, np.nan))]
        if bt:
            fig, (ax1, ax2) = plt.subplots(1, 2, figsize=FULL)
        else:
            fig, ax1 = plt.subplots(figsize=HALF)
            ax2 = None
        x = np.arange(len(order))
        ax1.bar(x, d["median"], color=[ALGO_COLORS[a] for a in order], width=0.65)
        ax1.set_yscale("log")
        ax1.set_ylabel("temps d'exécution (s)")
        ax1.set_title(f"Temps séquentiel, $n = {n}$")
        if ax2 is not None:
            ax2.bar(np.arange(len(bt)), nodes.loc[bt], color=[ALGO_COLORS[a] for a in bt], width=0.65)
            ax2.set_yscale("log")
            ax2.set_ylabel("nœuds visités")
            ax2.set_title(f"Taille de l'arbre exploré, $n = {n}$")
        for ax, labels in ((ax1, order), (ax2, bt)):
            if ax is None:
                continue
            ax.set_xticks(np.arange(len(labels)))
            ax.set_xticklabels([a.replace("godfrey_ref", "G-ref").replace("godfrey", "G-opt") for a in labels])
            ax.grid(axis="x", visible=False)
        base = float(d.loc["v0", "median"]) if "v0" in d.index else None
        if base:
            for i, a in enumerate(order):
                ax1.text(i, d.loc[a, "median"] * 1.15, f"×{base / d.loc[a, 'median']:.0f}",
                         ha="center", va="bottom", fontsize=7, color=INK)
        for i, a in enumerate(bt if ax2 is not None else []):
            ax2.text(i, nodes.loc[a] * 1.15, f"{nodes.loc[a] / 1e6:.1f} M", ha="center", va="bottom",
                     fontsize=7, color=INK)
        fig.tight_layout()
        self.save(fig, "seq_ablation")

    # -- OpenMP ------------------------------------------------------------
    def omp_strong(self) -> None:
        cfgs = []
        for algo, strat in (("v3", "dynamic"), ("godfrey", "static")):
            for n in sorted(self.sel(impl="omp", algo=algo, strategy=strat)["n"].unique()):
                d = self.sel(impl="omp", algo=algo, strategy=strat, n=n).sort_values("threads")
                if len(d) >= 3 and (algo == "v3" or d["depth"].max() == 0):
                    if algo == "v3":
                        d = d[d["depth"] == d["depth"].mode().iloc[0]]
                        d = d[d["chunk"] == 1]
                    if algo == "godfrey":
                        d = d[d["chunk"] == d["threads"]]  # default: one range per thread
                    cfgs.append((algo, strat, int(n), d))
        if not cfgs:
            return print("skip omp_strong: no data")

        fig, axes = plt.subplots(1, 3, figsize=(6.3, 2.4))
        tmax = 1
        styles = ["-", ":"]
        for algo, strat, n, d in cfgs:
            ref = self.seq_time(algo, n)
            refnote = ""
            if ref is None:
                one = d[d["threads"] == d["threads"].min()]
                ref = float(one["median"].iloc[0]) * int(one["threads"].iloc[0])
                refnote = "*"
            p = d["threads"].to_numpy()
            t = d["median"].to_numpy()
            speed = ref / t
            ls = styles[[c[2] for c in cfgs if c[0] == algo].index(n) % 2]
            lab = f"{ALGO_LABELS[algo]}, $n={n}${refnote}"
            col = ALGO_COLORS[algo]
            axes[0].errorbar(p, t, yerr=self.iqr(d), marker="o", capsize=2, color=col, ls=ls, label=lab)
            axes[1].plot(p, speed, marker="o", color=col, ls=ls, label=lab)
            axes[2].plot(p, speed / p, marker="o", color=col, ls=ls, label=lab)
            tmax = max(tmax, p.max())
        ideal = np.array([1, tmax])
        axes[1].plot(ideal, ideal, **IDEAL, label="idéal")
        axes[2].axhline(1.0, **IDEAL)
        axes[0].set_yscale("log")
        axes[0].set_ylabel("temps (s)")
        axes[1].set_ylabel("accélération $S(p)$")
        axes[2].set_ylabel("efficacité $E(p)$")
        axes[2].set_ylim(0, 1.1)
        axes[1].set_xscale("log", base=2)
        axes[1].set_yscale("log", base=2)
        for ax in axes:
            self.log2_cores(ax)
            ax.set_xlabel("threads $p$")
        axes[1].yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
        h, lab = axes[1].get_legend_handles_labels()
        fig.legend(h, lab, loc="lower center", ncol=3, bbox_to_anchor=(0.5, -0.08))
        fig.tight_layout(rect=(0, 0.1, 1, 1))
        self.save(fig, "omp_strong_scaling")
        self.karp_flatt(cfgs)

    def karp_flatt(self, cfgs) -> None:
        """Experimentally determined serial fraction e(p) = (1/S - 1/p) / (1 - 1/p)."""
        fig, ax = plt.subplots(figsize=HALF)
        for algo, strat, n, d in cfgs:
            ref = self.seq_time(algo, n)
            if ref is None:
                continue
            d = d[d["threads"] > 1]
            p = d["threads"].to_numpy(dtype=float)
            s = ref / d["median"].to_numpy()
            e = (1 / s - 1 / p) / (1 - 1 / p)
            ax.plot(p, e * 100, marker="o", color=ALGO_COLORS[algo], label=f"{ALGO_LABELS[algo]}, $n={n}$")
        if not ax.lines:
            plt.close(fig)
            return
        self.log2_cores(ax)
        ax.set_xlabel("threads $p$")
        ax.set_ylabel("fraction séquentielle $e(p)$ (%)")
        ax.legend(fontsize=7)
        self.save(fig, "omp_karp_flatt")

    def omp_strategies(self) -> None:
        df = self.sel(impl="omp", algo="v3")
        df = df[~df["strategy"].str.contains("@")]
        if df.empty:
            return print("skip omp_strategies: no data")
        n = int(df["n"].max())
        depth = int(df[df["n"] == n]["depth"].mode().iloc[0])
        df = df[(df["n"] == n) & (df["depth"] == depth) & (df["chunk"] == 1)]
        tvals = sorted(df.groupby("threads")["strategy"].nunique().loc[lambda s: s >= 4].index)
        if not tvals:
            return print("skip omp_strategies: no thread count with all strategies")
        strats = [s for s in ["static", "cyclic", "dynamic", "guided", "tasks"] if s in set(df["strategy"])]
        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=FULL)
        w = 0.8 / len(strats)
        for i, s in enumerate(strats):
            d = df[df["strategy"] == s].set_index("threads").reindex(tvals)
            x = np.arange(len(tvals)) + (i - (len(strats) - 1) / 2) * w
            ax1.bar(x, d["median"], width=w * 0.92, color=STRAT_COLORS[s], label=STRAT_LABELS[s],
                    yerr=self.iqr(d), capsize=1.5, error_kw=dict(ecolor=INK2, lw=0.8))
            ax2.bar(x, d["imbalance"], width=w * 0.92, color=STRAT_COLORS[s])
        for ax in (ax1, ax2):
            ax.set_xticks(np.arange(len(tvals)))
            ax.set_xticklabels([f"{t} threads" for t in tvals])
            ax.grid(axis="x", visible=False)
        ax1.set_ylabel("temps (s)")
        ax1.set_title(f"Backtracking v3, $n={n}$, profondeur {depth}")
        ax2.set_ylabel("déséquilibre max/moy. du temps actif")
        ax2.set_ylim(bottom=0.99)
        ax2.set_title("Équilibrage de charge")
        h, lab = ax1.get_legend_handles_labels()
        fig.legend(h, lab, loc="lower center", ncol=len(strats), bbox_to_anchor=(0.5, -0.04))
        fig.tight_layout(rect=(0, 0.07, 1, 1))
        self.save(fig, "omp_strategies")

    def omp_granularity(self) -> None:
        df = self.sel(impl="omp", algo="v3", strategy=["static", "dynamic"], chunk=1)
        if df.empty:
            return print("skip omp_granularity: no data")
        tmax = int(df["threads"].max())
        n = int(df["n"].max())
        df = df[(df["threads"] == tmax) & (df["n"] == n)]
        if df["depth"].nunique() < 3:
            return print("skip omp_granularity: fewer than 3 depths")
        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=FULL)
        for s in ("static", "dynamic"):
            d = df[df["strategy"] == s].sort_values("tasks")
            ax1.errorbar(d["tasks"], d["median"], yerr=self.iqr(d), marker="o", capsize=2,
                         color=STRAT_COLORS[s], label=STRAT_LABELS[s])
            ax2.plot(d["tasks"], d["imbalance"], marker="o", color=STRAT_COLORS[s], label=STRAT_LABELS[s])
            if s == "dynamic":
                for _, r in d.iterrows():
                    for ax in (ax1, ax2):
                        ax.text(r["tasks"], 0.97, f"d={int(r['depth'])}", transform=ax.get_xaxis_transform(),
                                ha="center", va="top", fontsize=6.5, color=INK2)
        ax2.axhline(1.0, **IDEAL)
        for ax in (ax1, ax2):
            lo, hi = ax.get_ylim()
            ax.set_ylim(lo, hi + 0.12 * (hi - lo))
            ax.set_xscale("log")
            ax.set_xlabel("nombre de tâches (échelle log.)")
        ax1.set_ylabel("temps (s)")
        ax2.set_ylabel("déséquilibre max/moy.")
        ax1.set_title(f"v3, $n={n}$, {tmax} threads", pad=14)
        ax2.set_title("Équilibrage", pad=14)
        ax1.legend(loc="center right")
        fig.tight_layout()
        self.save(fig, "omp_granularity")

    # -- MPI / hybrid --------------------------------------------------------
    def mpi_strategies(self) -> None:
        df = self.sel(impl="mpi", algo="v3")
        df = df[~df["strategy"].str.contains("@")]
        if df.empty:
            return print("skip mpi_strategies: no data")
        n = int(df["n"].max())
        df = df[df["n"] == n]
        procs = sorted(df["procs"].unique())
        strats = [s for s in ["block", "cyclic", "master", "rma"] if s in set(df["strategy"])]
        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=FULL)
        for s in strats:
            d = df[df["strategy"] == s].sort_values("procs")
            ax1.errorbar(d["procs"], d["median"], yerr=self.iqr(d), marker="o", capsize=2,
                         color=STRAT_COLORS[s], label=STRAT_LABELS[s])
            ax2.plot(d["procs"], d["imbalance"], marker="o", color=STRAT_COLORS[s], label=STRAT_LABELS[s])
        ax2.axhline(1.0, **IDEAL)
        for ax in (ax1, ax2):
            self.log2_cores(ax)
            ax.set_xticks(procs)
            ax.set_xlabel("processus MPI")
        ax1.set_yscale("log")
        ax1.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
        ax1.yaxis.set_minor_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
        ax1.set_ylabel("temps (s)")
        ax1.set_title(f"Backtracking v3, $n={n}$")
        ax2.set_ylabel("déséquilibre max/moy.")
        ax2.set_title("Équilibrage entre processus")
        ax1.legend()
        fig.tight_layout()
        self.save(fig, "mpi_strategies")

    def scaling_all(self) -> None:
        """Speedup of every implementation against the sequential reference."""
        rows = []
        for impl, algo, strat in (("omp", "v3", "dynamic"), ("mpi", "v3", "rma"), ("hybrid", "v3", "rma"),
                                  ("omp", "godfrey", "static"), ("mpi", "godfrey", "block"),
                                  ("hybrid", "godfrey", "block")):
            d = self.sel(impl=impl, algo=algo, strategy=strat)
            if impl == "omp" and algo == "v3":
                d = d[d["chunk"] == 1]
            if impl == "omp" and algo == "godfrey":
                d = d[d["chunk"] == d["threads"]]
            for n in d["n"].unique():
                ref = self.seq_time(algo, int(n))
                if ref is None:
                    continue
                dn = d[d["n"] == n]
                if impl == "omp" and algo == "v3":
                    dn = dn[dn["depth"] == dn["depth"].mode().iloc[0]]
                best = dn.loc[dn.groupby("cores")["median"].idxmin()]
                for _, r in best.iterrows():
                    rows.append(dict(impl=impl, algo=algo, n=int(n), cores=int(r["cores"]),
                                     speedup=ref / r["median"]))
        if not rows:
            return print("skip scaling_all: no data")
        df = pd.DataFrame(rows)
        markers = {"omp": "o", "mpi": "s", "hybrid": "^"}
        names = {"omp": "OpenMP", "mpi": "MPI", "hybrid": "hybride"}
        fig, ax = plt.subplots(figsize=(4.6, 3.0))
        for (impl, algo), d in df.groupby(["impl", "algo"]):
            counts = d.groupby("n").size()
            n_best = max(counts.index, key=lambda k: (counts[k], k))  # most points, then largest n
            d = d[d["n"] == n_best].sort_values("cores")
            if len(d) < 2:
                continue
            ax.plot(d["cores"], d["speedup"], marker=markers[impl], color=ALGO_COLORS[algo],
                    ls="-" if impl == "omp" else ("--" if impl == "mpi" else ":"),
                    label=f"{names[impl]}, {'backtracking v3' if algo == 'v3' else 'Godfrey'}, $n={n_best}$")
        cmax = df["cores"].max()
        ax.plot([1, cmax], [1, cmax], **IDEAL, label="idéal")
        ax.set_xscale("log", base=2)
        ax.set_yscale("log", base=2)
        self.log2_cores(ax)
        ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}"))
        ax.set_xlabel("cœurs (processus × threads)")
        ax.set_ylabel("accélération vs séquentiel")
        ax.legend(fontsize=6.5, loc="upper left")
        self.save(fig, "scaling_comparison")

    def hybrid_splits(self) -> None:
        df = self.sel(impl="hybrid")
        if df.empty:
            return print("skip hybrid_splits: no data")
        mpi = self.sel(impl="mpi", algo="v3", strategy="rma")
        fig, axes = plt.subplots(1, 2, figsize=FULL)
        for ax, algo, strats in ((axes[0], "v3", ["static", "rma"]), (axes[1], "godfrey", ["block"])):
            d = df[df["algo"] == algo]
            if d.empty:
                ax.set_visible(False)
                continue
            n = int(d["n"].max())
            d = d[d["n"] == n]
            cores = int(d["cores"].max())
            d = d[d["cores"] == cores].copy()
            d["split"] = d["procs"].astype(str) + "×" + d["threads"].astype(str)
            splits = d.sort_values("procs")["split"].unique().tolist()
            w = 0.8 / len(strats)
            for i, s in enumerate(strats):
                ds = d[d["strategy"] == s].set_index("split").reindex(splits)
                x = np.arange(len(splits)) + (i - (len(strats) - 1) / 2) * w
                col = STRAT_COLORS[s] if algo == "v3" else ALGO_COLORS["godfrey"]
                ax.bar(x, ds["median"], width=w * 0.92, color=col, yerr=self.iqr(ds), capsize=1.5,
                       error_kw=dict(ecolor=INK2, lw=0.8), label=STRAT_LABELS.get(s, s))
            if algo == "v3":
                m = mpi[(mpi["n"] == n) & (mpi["cores"] == cores)]
                if len(m):
                    ax.axhline(float(m["median"].iloc[0]), color=INK, ls=":", lw=1.2,
                               label=f"MPI pur, {cores} processus (RMA)")
                ax.legend(fontsize=7, loc="lower center", bbox_to_anchor=(0.5, -0.42), ncol=3)
            ax.set_xticks(np.arange(len(splits)))
            ax.set_xticklabels(splits)
            ax.grid(axis="x", visible=False)
            ax.set_xlabel("processus × threads")
            ax.set_ylabel("temps (s)")
            ax.set_title(f"{'Backtracking v3' if algo == 'v3' else 'Godfrey'}, $n={n}$, {cores} cœurs")
        fig.tight_layout()
        self.save(fig, "hybrid_splits")

    def weak_scaling(self) -> None:
        df = self.sel(impl="mpi", algo="godfrey", strategy="weak").sort_values("procs")
        if len(df) < 2:
            return print("skip weak_scaling: no data")
        t1 = float(df[df["procs"] == df["procs"].min()]["median"].iloc[0])
        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=FULL)
        ax1.errorbar(df["procs"], df["median"], yerr=self.iqr(df), marker="o", capsize=2,
                     color=ALGO_COLORS["godfrey"], label="mesuré")
        ax1.axhline(t1, **IDEAL, label="idéal (constant)")
        ax2.plot(df["procs"], t1 / df["median"], marker="o", color=ALGO_COLORS["godfrey"])
        ax2.axhline(1.0, **IDEAL)
        ax2.set_ylim(0, 1.1)
        for ax in (ax1, ax2):
            self.log2_cores(ax)
            ax.set_xlabel("processus MPI $p$")
        ax1.set_ylim(bottom=0)
        ax1.set_ylabel("temps (s)")
        ax1.set_title(f"Godfrey, {int(df['chunk'].iloc[0]):,} pas de Gray par processus".replace(",", " "))
        ax2.set_ylabel("efficacité faible $T(1)/T(p)$")
        ax1.legend()
        fig.tight_layout()
        self.save(fig, "weak_scaling")

    def variability(self) -> None:
        df = self.s[(self.s["reps"] >= 3) & (self.s["median"] > 0.05)]
        if df.empty:
            return print("skip variability: no data")
        impls = [i for i in ["seq", "omp", "mpi", "hybrid"] if i in set(df["impl"])]
        fig, ax = plt.subplots(figsize=HALF)
        data = [df[df["impl"] == i]["cv"].dropna() * 100 for i in impls]
        bp = ax.boxplot(data, widths=0.5, patch_artist=True, medianprops=dict(color=INK))
        for patch in bp["boxes"]:
            patch.set_facecolor("#cfe2f8")
            patch.set_edgecolor(INK2)
        ax.set_xticks(range(1, len(impls) + 1))
        ax.set_xticklabels(impls)
        ax.set_ylabel("coefficient de variation (%)")
        ax.set_title("Dispersion des répétitions")
        ax.grid(axis="x", visible=False)
        self.note(ax, "configurations > 50 ms, ≥ 3 répétitions")
        self.save(fig, "variability")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--summary", type=Path, default=ROOT / "results" / "processed" / "summary.csv")
    ap.add_argument("--machine", required=True, help="machine label in the CSV (e.g. romeo)")
    ap.add_argument("--out", type=Path, default=None)
    args = ap.parse_args()

    setup_style()
    summary = pd.read_csv(args.summary)
    summary = summary[summary["machine"] == args.machine]
    if summary.empty:
        raise SystemExit(f"no data for machine {args.machine!r}")
    out = args.out or ROOT / "figures" / args.machine
    f = Figures(summary, out, args.machine)
    for step in (f.seq_time_vs_n, f.seq_ablation, f.omp_strong, f.omp_strategies, f.omp_granularity,
                 f.mpi_strategies, f.scaling_all, f.hybrid_splits, f.weak_scaling, f.variability):
        step()
    print(f"{len(f.made)} figures in {out}: {', '.join(f.made)}")


if __name__ == "__main__":
    main()
