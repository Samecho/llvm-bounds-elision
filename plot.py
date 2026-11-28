import argparse
import json
from pathlib import Path
from statistics import median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("data", type=Path)
    parser.add_argument("image", type=Path)
    args = parser.parse_args()
    builds = json.loads(args.data.read_text())["builds"]
    fig, plots = plt.subplots(1, 3, figsize=(9.8, 3.25), layout="constrained")
    colors = ["#6a7881", "#1c8492"]
    labels = ["LLVM -O2", "Pass + -O2"]
    measurements = [
        ("Safe scan runtime", "Median µs/call", [median(row["ns_per_call"]) / 1000 for row in builds.values()]),
        ("Safe scan code size", "Function bytes", [row["scan_bytes"] for row in builds.values()]),
        ("Too-short inputs", "Observed traps", [row["traps"] for row in builds.values()]),
    ]
    for ax, (title, units, values) in zip(plots, measurements):
        bars = ax.bar(labels, values, color=colors, width=0.58)
        ax.bar_label(bars, fmt="%.3g", padding=2)
        ax.set_ylim(0, max(values) * 1.18)
        ax.set_title(title, loc="left")
        ax.set_ylabel(units)
        ax.spines[["top", "right"]].set_visible(False)
        ax.grid(axis="y", alpha=0.18)
        ax.set_axisbelow(True)
    fig.savefig(args.image, dpi=160)


if __name__ == "__main__":
    main()
