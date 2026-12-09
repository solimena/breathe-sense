#!/usr/bin/env python3
"""Plot the ACTUAL quantized output (transmitted codes) of the build 6ece14f and the 16/32/64-level candidate profiles
against the ideal continuous curve, white and green, 0 lux, 12 breaths/min 1:1, plus the lux -> peak-code map.
Input: CSVs written by `led-profiles <dir>`; output: an SVG. Deterministic host replay; not an optical measurement."""
import csv, sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

src, out = sys.argv[1], sys.argv[2]
names = ["6ece14f (existing)", "P16", "P32 (selected default)", "P64"]
def load(i, colour):
    with open(f"{src}/profile_{i}_{colour}.csv") as f:
        return [{k: float(v) for k, v in r.items()} for r in csv.DictReader(f)]

fig = plt.figure(figsize=(12, 8.2))
gs = fig.add_gridspec(3, 4, height_ratios=[1, 1, .9])
colours = {"white": "#444444", "green": "#3f9c68"}
for col, name in enumerate(names):
    for row, colour in enumerate(["white", "green"]):
        ax = fig.add_subplot(gs[row, col])
        d = [r for r in load(col, colour) if r["t_ms"] <= 10000]
        t = [r["t_ms"] / 1000 for r in d]
        top = max(r["level"] for r in d)
        ax.plot(t, [r["ideal"] ** 0.75 * top for r in d], color="#bbbbbb", lw=2.2, label="ideal continuous (E^0.75 x peak)")
        ax.step(t, [r["level"] for r in d], where="post", color=colours[colour], lw=1.3, label="transmitted code (100 Hz)")
        ax.set_title(f"{name}\n{colour}: {int(top)} non-zero codes", fontsize=8.5)
        ax.grid(alpha=.25)
        if col == 0: ax.set_ylabel("native code")
        if row == 1: ax.set_xlabel("time (s)")
        if row == 0 and col == 0: ax.legend(fontsize=6.5, loc="upper right")
ax = fig.add_subplot(gs[2, :])
lux = [0, 1, 2, 5, 10, 30, 100, 300]
import math
def frac(l, d): return d + (1 - d) * min(1.0, math.log1p(l) / math.log1p(300))
for name, ceiling, dark, c in [("6ece14f (existing)", 10, .3, "#b3402a"), ("P16", 20, .8, "#8e8e8e"), ("P32 (selected default)", 40, .8, "#1f6f8b"), ("P64", 80, .8, "#6a4c93")]:
    ax.plot(range(len(lux)), [int(ceiling * frac(l, dark) + 1e-9) for l in lux], marker="o", color=c, label=name, lw=2 if "P32" in name else 1.2)
ax.set_xticks(range(len(lux))); ax.set_xticklabels([str(l) for l in lux])
ax.set_xlabel("ambient illuminance (lux, BH1750 effective value)"); ax.set_ylabel("peak white code")
ax.set_title("Peak white code versus ambient light (hard bound 96; soft-green codes = white codes / 0.93 at equal nominal luma)", fontsize=9)
ax.grid(alpha=.25); ax.legend(fontsize=7)
fig.suptitle("Transmitted brightness codes: existing build vs 16/32/64-level candidates (replay of the real controller and renderer; not an optical measurement)", fontsize=10)
fig.tight_layout()
fig.savefig(out, format="svg")
