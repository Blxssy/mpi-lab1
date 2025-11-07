import argparse
import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument("--outdir", required=True)
args = p.parse_args()
outdir = Path(args.outdir)
outdir.mkdir(parents=True, exist_ok=True)

df = pd.read_csv("results_task1.csv")
base = df[(df["algo"] == "first") & (df["np"] == 1)]
if base.empty:
    raise SystemExit("В results_task1.csv нет строки для first,np=1")
T1 = float(base["seconds"].iloc[0])

def plot_time(algo: str, filename: str):
    sub = df[df["algo"] == algo].sort_values("np").copy()
    if sub.empty:
        print(f"skip {algo}: нет данных")
        return
    plt.figure(figsize=(6,4))
    plt.plot(sub["np"], sub["seconds"], marker="o")
    plt.title(f"{algo} — Время")
    plt.xlabel("Число процессов (P)")
    plt.ylabel("Время, с")
    plt.grid(True, alpha=0.3)
    plt.tight_layout()
    plt.savefig(outdir/filename, dpi=150)
    print("Saved:", outdir/filename)

for algo in ["second", "third"]:
    plot_time(algo, f"time_task1_{algo}.png")

plt.figure(figsize=(6,4))
for algo in ["second", "third"]:
    sub = df[df["algo"] == algo].sort_values("np").copy()
    if sub.empty:
        continue
    sub["speedup"] = T1 / sub["seconds"]
    plt.plot(sub["np"], sub["speedup"], marker="o", label=algo)
plt.title("Ускорение S(P)")
plt.xlabel("Число процессов (P)")
plt.ylabel("S(P) = T(1)/T(P)")
plt.grid(True, alpha=0.3)
plt.legend()
plt.tight_layout()
plt.savefig(outdir/"speedup_task1.png", dpi=150)
print("Saved:", outdir/"speedup_task1.png")

plt.figure(figsize=(6,4))
for algo in ["second", "third"]:
    sub = df[df["algo"] == algo].sort_values("np").copy()
    if sub.empty:
        continue
    sub["efficiency"] = (T1 / sub["seconds"]) / sub["np"]
    plt.plot(sub["np"], sub["efficiency"], marker="o", label=algo)
plt.title("Эффективность E(P)")
plt.xlabel("Число процессов (P)")
plt.ylabel("E(P) = S(P)/P")
plt.grid(True, alpha=0.3)
plt.legend()
plt.tight_layout()
plt.savefig(outdir/"efficiency_task1.png", dpi=150)
print("Saved:", outdir/"efficiency_task1.png")
