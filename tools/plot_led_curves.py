#!/usr/bin/env python3
"""Plot requested (floating point) intensity and transmitted codes over three cycles for the failed and corrected renderers.
Input: CSVs written by `led-curves <dir>`; output: an SVG. Software replay only; not an optical measurement."""
import csv, sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

src, out = sys.argv[1], sys.argv[2]
def load(name):
    with open(f"{src}/curve_{name}.csv") as f:
        rows = list(csv.DictReader(f))
    return [{k: float(v) for k, v in r.items()} for r in rows]

fig, axes = plt.subplots(2, 2, figsize=(11, 6.4), sharex=True)
cases = [("lux0", "dark room, ceiling 10 (3 white codes)"), ("lux500", "bright room, ceiling 10 (10 white codes)")]
for col, (lux, title) in enumerate(cases):
    for row, (variant, label, color) in enumerate([("failed", "Failed build 6865f2f: always-lit 10 % + dithering", "#b3402a"),
                                                     ("corrected", "Corrected: natural zero endpoint, no dithering", "#1f6f8b")]):
        ax = axes[row][col]
        d = [r for r in load(f"{variant}_{lux}") if r["t_ms"] <= 15000]
        t = [r["t_ms"] / 1000 for r in d]
        ax.plot(t, [r["requested"] for r in d], color="#888888", lw=1.2, label="requested (float codes)")
        ax.step(t, [r["level"] for r in d], where="post", color=color, lw=1.4, label="transmitted code (100 Hz)")
        ax.set_title(f"{label}\n{title}", fontsize=8.5)
        ax.set_ylabel("code")
        ax.grid(alpha=.25)
        if row == 0 and col == 0:
            ax.legend(fontsize=7, loc="upper right")
for ax in axes[1]:
    ax.set_xlabel("time (s), 12 breaths/min 1:1, three cycles")
fig.suptitle("LED breathing curve: requested vs transmitted (deterministic replay of the real controller and renderer)", fontsize=10)
fig.tight_layout()
fig.savefig(out, format="svg")
