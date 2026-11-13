"""
Plot closed-loop trajectories produced by the automaton-based controller.
Requires: matplotlib, pandas  →  pip install matplotlib pandas
Run AFTER the C++ binary has written trajectories_fig6.csv / trajectories_fig7.csv.
"""

import matplotlib.pyplot as plt
import matplotlib.patches as patches
import pandas as pd

# ── Region geometry ──────────────────────────────────────────────────────────
# (x_lo, y_lo, width, height)
REGIONS = {
    "R1": (4.0, 8.5, 1.0, 1.0),
    "R2": (8.5, 2.0, 1.0, 1.0),
    "R3": (2.0, 0.5, 1.0, 1.0),
    "R4": (3.0, 3.0, 4.0, 4.0),
}
REGION_STYLE = {
    "R1": dict(facecolor="#f5f0a0", edgecolor="#8c8c00", linewidth=1.5, zorder=2),
    "R2": dict(facecolor="#b8d8f0", edgecolor="#2060a0", linewidth=1.5, zorder=2),
    "R3": dict(facecolor="#b8e8b8", edgecolor="#206020", linewidth=1.5, zorder=2),
    "R4": dict(facecolor="#f4a080", edgecolor="#c04000", linewidth=1.5, alpha=0.7, zorder=1),
}


def draw_regions(ax):
    for name, (x, y, w, h) in REGIONS.items():
        ax.add_patch(patches.Rectangle((x, y), w, h, **REGION_STYLE[name]))
        if name != "R4":
            ax.text(x + w / 2, y + h / 2, name,
                    ha="center", va="center", fontsize=8, fontweight="bold", zorder=3)


def style_axes(ax, title):
    ax.set_xlim(0, 10)
    ax.set_ylim(0, 10)
    ax.set_xlabel("$x_1$", fontsize=11)
    ax.set_ylabel("$x_2$", fontsize=11)
    ax.set_title(title, fontsize=10)
    ax.set_aspect("equal")
    ax.grid(True, linestyle="--", linewidth=0.4, alpha=0.4)


# ── Figure 6 — two clean trajectories ────────────────────────────────────────
try:
    df6 = pd.read_csv("trajectories_fig6.csv")

    fig, ax = plt.subplots(figsize=(5.5, 5.5))
    draw_regions(ax)

    colors = {1: "#2255cc", 2: "#cc5500"}
    labels = {1: "(0.5, 4.5, 0)", 2: "(0.5, 4.0, 0)"}

    for tid, color in colors.items():
        t = df6[df6["traj_id"] == tid]
        x, y = t["x1"].values, t["x2"].values
        ax.plot(x, y, color=color, linewidth=1.4, zorder=4, label=labels[tid])
        # step markers every 2 points
        ax.plot(x[::2], y[::2], "o", color=color, markersize=2.5, zorder=5)
        # start marker
        ax.plot(x[0], y[0], "s", color=color, markersize=6, zorder=6)

    style_axes(ax, "Figure 6 – Closed-loop trajectories\nfor two initial conditions")
    ax.legend(fontsize=8, loc="upper right")
    fig.tight_layout()
    fig.savefig("figure6.png", dpi=150)
    print("Saved figure6.png")

except FileNotFoundError:
    print("trajectories_fig6.csv not found — run the C++ binary first.")

# ── Figure 7 — 50 noisy trajectories ─────────────────────────────────────────
try:
    df7 = pd.read_csv("trajectories_fig7.csv")

    fig, ax = plt.subplots(figsize=(5.5, 5.5))
    draw_regions(ax)

    for tid in df7["traj_id"].unique():
        t = df7[df7["traj_id"] == tid]
        ax.plot(t["x1"].values, t["x2"].values,
                color="#cc1111", linewidth=0.6, alpha=0.5, zorder=4)

    # mark start
    ax.plot(6.8, 9.0, "o", color="#cc1111", markersize=5, zorder=6)

    style_axes(ax, "Figure 7 – 50 noisy trajectories from (6.8, 9, 0)")
    fig.tight_layout()
    fig.savefig("figure7.png", dpi=150)
    print("Saved figure7.png")

except FileNotFoundError:
    print("trajectories_fig7.csv not found — run the C++ binary first.")

plt.show()  # show all figures at once
