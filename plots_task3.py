import argparse
import pandas as pd
import matplotlib.pyplot as plt
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument("--outdir", required=True)
args = p.parse_args()
outdir = Path(args.outdir)
outdir.mkdir(parents=True, exist_ok=True)

df = pd.read_csv("results_task3.csv").sort_values("np")
if (df["np"] == 1).sum() == 0:
    raise SystemExit("В results_task3.csv нет np=1 — добавьте его в bench3")

T1 = float(df[df["np"] == 1]["seconds"].iloc[0])

plt.figure(figsize=(6,4))
plt.plot(df["np"], df["seconds"], marker="o")
plt.title("Cannon: время")
plt.xlabel("P")
plt.ylabel("сек")
plt.grid(True, alpha=0.3)
plt.tight_layout()
plt.savefig(outdir/"time_task3.png", dpi=150)
print("Saved:", outdir/"time_task3.png")

speedup = T1 / df["seconds"]
plt.figure(figsize=(6,4))
plt.plot(df["np"], speedup, marker="o")
plt.title("Cannon: ускорение")
plt.xlabel("P")
plt.ylabel("S(P)")
plt.grid(True, alpha=0.3)
plt.tight_layout()
plt.savefig(outdir/"speedup_task3.png", dpi=150)
print("Saved:", outdir/"speedup_task3.png")
