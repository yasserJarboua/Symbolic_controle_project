"""Plots of the synthesized controller.

    python visualize.py                      # 6 rooms, 40 steps
    python visualize.py --rooms 8 --steps 80 --seed 3 --show

Writes closed_loop.png (room temperatures under two admissible policies) and
controller_table.png (which heater settings the controller allows).
"""
from __future__ import annotations

import argparse

import matplotlib.pyplot as plt
import numpy as np

from controller import SafetyController, step
from model import Params

SURFACE, INK, INK2, MUTED, GRID, AXIS = "#fcfcfb", "#0b0b0b", "#52514e", "#898781", "#e1e0d9", "#c3c2b7"
SERIES = ["#2a78d6", "#eb6834", "#1baf7a", "#eda100", "#e87ba4", "#008300", "#6250d6", "#e34948"]
ALLOWED, FORBIDDEN = "#2a78d6", "#f0efec"

plt.rcParams.update({
    "figure.facecolor": SURFACE, "axes.facecolor": SURFACE, "savefig.facecolor": SURFACE,
    "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "text.color": INK,
    "xtick.color": MUTED, "ytick.color": MUTED, "xtick.labelcolor": INK2, "ytick.labelcolor": INK2,
    "axes.spines.top": False, "axes.spines.right": False, "font.size": 10,
    "axes.titlesize": 11, "axes.titleweight": "bold", "axes.titlelocation": "left",
})


def closed_loop(rooms: int, steps: int, seed: int, path: str):
    p = Params()
    ctl = SafetyController(p)
    rng = np.random.default_rng(seed)
    T0 = rng.choice([17.0, 22.0], rooms)          # every room starts at an extreme
    policies = [("min", "Least heating the controller allows"),
                ("random", "Random choice among allowed settings")]
    fig, axes = plt.subplots(1, 2, figsize=(11, 4.2), sharey=True)
    shown = min(rooms, len(SERIES))
    for ax, (policy, title) in zip(axes, policies):
        T, hist = T0.copy(), [T0.copy()]
        for _ in range(steps):
            T = step(p, T, ctl.u_values[ctl.control(T, policy, rng)])
            hist.append(T.copy())
        hist = np.array(hist)
        for i in range(shown):
            ax.plot(hist[:, i], color=SERIES[i], lw=2, label=f"Room {i + 1}")
        for bound in (17, 22):
            ax.axhline(bound, color=INK2, lw=1, ls=(0, (4, 3)))
        ax.text(steps, 22.08, "safe limit 22 °C", ha="right", va="bottom", color=INK2, fontsize=9)
        ax.text(steps, 16.92, "safe limit 17 °C", ha="right", va="top", color=INK2, fontsize=9)
        ax.set_title(title)
        ax.set_xlabel("Time step")
        ax.set_xlim(0, steps)
        ax.set_ylim(16.4, 22.6)
        ax.grid(axis="y", color=GRID, lw=0.8)
        ax.set_axisbelow(True)
    axes[0].set_ylabel("Temperature (°C)")
    axes[1].legend(loc="center left", bbox_to_anchor=(1.01, 0.5), frameon=False)
    note = "" if shown == rooms else f" (first {shown} of {rooms} rooms drawn)"
    fig.suptitle(f"Closed loop, {rooms} rooms, each starting at 17 or 22 °C{note}",
                 x=0.01, ha="left", fontsize=12, fontweight="bold")
    fig.tight_layout(rect=(0, 0, 1, 0.94))
    fig.savefig(path, dpi=150)
    return fig


def controller_table(path: str):
    p = Params()
    mask = SafetyController(p).mask                # [left, self, right]; depends on left + right
    nd = p.nd
    fig, axes = plt.subplots(1, p.nu, figsize=(11, 3.9), sharey=True)
    for u, ax in enumerate(axes):
        grid = np.zeros((nd, 2 * nd - 1), dtype=bool)        # [own cell, neighbour cell sum]
        for a in range(nd):
            for c in range(nd):
                grid[:, a + c] = (mask[a, :, c] >> u) & 1
        for b in range(nd):
            for s in range(2 * nd - 1):
                ax.add_patch(plt.Rectangle((17 + 0.25 * s, 17 + 0.5 * b), 0.25, 0.5,
                                           facecolor=ALLOWED if grid[b, s] else FORBIDDEN,
                                           edgecolor=SURFACE, lw=1.5))
        ax.set_title(f"Heater at {float(p.inputs[u]):g}")
        ax.set_xlim(17, 17 + 0.25 * (2 * nd - 1))
        ax.set_ylim(17, 22)
        ax.set_xlabel("Neighbours' average temperature (°C)")
        ax.tick_params(length=0)
    axes[0].set_ylabel("Room's own temperature (°C)")
    handles = [plt.Rectangle((0, 0), 1, 1, facecolor=ALLOWED), plt.Rectangle((0, 0), 1, 1, facecolor=FORBIDDEN, edgecolor=AXIS)]
    fig.legend(handles, ["Allowed", "Forbidden"], loc="upper right", ncol=2, frameon=False)
    fig.suptitle("Which heater settings the controller allows", x=0.01, ha="left",
                 fontsize=12, fontweight="bold")
    fig.tight_layout(rect=(0, 0, 1, 0.93))
    fig.savefig(path, dpi=150)
    return fig


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--rooms", type=int, default=6)
    ap.add_argument("--steps", type=int, default=40)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--show", action="store_true", help="open the figures in a window")
    a = ap.parse_args()
    closed_loop(a.rooms, a.steps, a.seed, "closed_loop.png")
    controller_table("controller_table.png")
    print("wrote closed_loop.png and controller_table.png")
    if a.show:
        plt.show()
