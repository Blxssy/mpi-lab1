import argparse
import pandas as pd
import matplotlib.pyplot as plt
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument("--outdir", required=True)
args = p.parse_args()
outdir = Path(args.outdir)
outdir.mkdir(parents=True, exist_ok=True)

def try_load(path):
    try:
        df = pd.read_csv(path)
        if df.empty:
            return None
        return df
    except Exception:
        return None

row = try_load("results_task2_row.csv")
col = try_load("results_task2_col.csv")
blk = try_load("results_task2_block.csv")

def plot_time(df, mode):
    if df is None:
        print(f"skip {mode}: нет данных")
        return
    s = df.sort_values("np")
    plt.figure(figsize=(6,4))
    plt.plot(s["np"], s["seconds"], marker="o")
    plt.title(f"{mode}: время")
    plt.xlabel("P")
    plt.ylabel("сек")
    plt.grid(True, alpha=0.3)
    plt.tight_layout()
    plt.savefig(outdir / f"time_task2_{mode}.png", dpi=150)
    print("Saved:", outdir / f"time_task2_{mode}.png")

def plot_speed_eff(df, mode):
    if df is None:
        return
    s = df.sort_values("np").copy()
    if (s["np"] == 1).sum() == 0:
        print(f"skip speed/eff for {mode}: нет baseline np=1")
        return
    T1 = float(s[s["np"] == 1]["seconds"].iloc[0])
    s["speedup"] = T1 / s["seconds"]
    s["eff"] = s["speedup"] / s["np"]

    plt.figure(figsize=(6,4))
    plt.plot(s["np"], s["speedup"], marker="o")
    plt.title(f"{mode}: ускорение")
    plt.xlabel("P")
    plt.ylabel("S(P)")
    plt.grid(True, alpha=0.3)
    plt.tight_layout()
    plt.savefig(outdir / f"speedup_task2_{mode}.png", dpi=150)
    print("Saved:", outdir / f"speedup_task2_{mode}.png")

    plt.figure(figsize=(6,4))
    plt.plot(s["np"], s["eff"], marker="o")
    plt.title(f"{mode}: эффективность")
    plt.xlabel("P")
    plt.ylabel("E(P)")
    plt.grid(True, alpha=0.3)
    plt.tight_layout()
    plt.savefig(outdir / f"efficiency_task2_{mode}.png", dpi=150)
    print("Saved:", outdir / f"efficiency_task2_{mode}.png")

for df, m in [(row,"row"), (col,"col"), (blk,"block")]:
    plot_time(df, m)
    plot_speed_eff(df, m)
