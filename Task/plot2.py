"""
Plot closed-loop trajectories for the SEQUENTIAL example (R1 -> R2 -> R3).
Run after automata2.exe has written trajectories2_fig6.csv / trajectories2_fig7.csv.
"""

import matplotlib.pyplot as plt
import matplotlib.patches as patches
import pandas as pd

# ── Region geometry  (x_lo, y_lo, width, height) ────────────────────────────
REGIONS = {
    "R1": (0.5, 8.5, 1.0, 1.0),   # top-left  waypoint
    "R2": (8.5, 8.5, 1.0, 1.0),   # top-right waypoint
    "R3": (4.5, 0.5, 1.0, 1.0),   # bottom-center goal
    "R4": (2.0, 3.0, 6.0, 4.0),   # central obstacle
}
REGION_STYLE = {
    "R1": dict(facecolor="#f5f0a0", edgecolor="#8c8c00", linewidth=1.5, zorder=2),
    "R2": dict(facecolor="#d8b4f8", edgecolor="#6020a0", linewidth=1.5, zorder=2),
    "R3": dict(facecolor="#b8e8b8", edgecolor="#206020", linewidth=1.5, zorder=2),
    "R4": dict(facecolor="#f4a080", edgecolor="#c04000", linewidth=1.5, alpha=0.7, zorder=1),
}


def draw_regions(ax):
    for name, (x, y, w, h) in REGIONS.items():
        ax.add_patch(patches.Rectangle((x, y), w, h, **REGION_STYLE[name]))
        if name != "R4":
            ax.text(x + w / 2, y + h / 2, name,
                    ha="center", va="center", fontsize=9, fontweight="bold", zorder=3)
    # label obstacle in its center
    ax.text(5.0, 5.0, "R4\n(obstacle)",
            ha="center", va="center", fontsize=9, color="#802000", zorder=3)
    # annotate the order with arrows
    ax.annotate("①", xy=(1.0, 9.0), fontsize=11, color="#6a6a00",
                ha="center", va="center", zorder=4)
    ax.annotate("②", xy=(9.0, 9.0), fontsize=11, color="#5a0090",
                ha="center", va="center", zorder=4)
    ax.annotate("③", xy=(5.0, 1.0), fontsize=11, color="#206020",
                ha="center", va="center", zorder=4)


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
    df6 = pd.read_csv("trajectories2_fig6.csv")

    fig, ax = plt.subplots(figsize=(5.5, 5.5))
    draw_regions(ax)

    colors = {1: "#2255cc", 2: "#cc5500"}
    init_labels = {1: "start (0.5, 4.5, 0)", 2: "start (9.5, 4.5, π)"}

    for tid, color in colors.items():
        t = df6[df6["traj_id"] == tid]
        x, y = t["x1"].values, t["x2"].values
        if len(x) < 2:
            print(f"Trajectory {tid} has only {len(x)} point(s) — not in winning set?")
            continue
        ax.plot(x, y, color=color, linewidth=1.4, zorder=4, label=init_labels[tid])
        ax.plot(x[::2], y[::2], "o", color=color, markersize=2.5, zorder=5)
        ax.plot(x[0], y[0], "s", color=color, markersize=7, zorder=6)   # start

    style_axes(ax,
        "Closed-loop trajectories — sequential spec\n"
        r"$R_1 \rightarrow R_2 \rightarrow R_3$,  avoid $R_4$")
    ax.legend(fontsize=8, loc="lower right")
    fig.tight_layout()
    fig.savefig("figure2_6.png", dpi=150)
    print("Saved figure2_6.png")

except FileNotFoundError:
    print("trajectories2_fig6.csv not found — run automata2.exe first.")

# ── Figure 7 — 50 noisy trajectories ─────────────────────────────────────────
try:
    df7 = pd.read_csv("trajectories2_fig7.csv")

    fig, ax = plt.subplots(figsize=(5.5, 5.5))
    draw_regions(ax)

    for tid in df7["traj_id"].unique():
        t = df7[df7["traj_id"] == tid]
        ax.plot(t["x1"].values, t["x2"].values,
                color="#cc1111", linewidth=0.6, alpha=0.5, zorder=4)

    ax.plot(0.5, 1.0, "o", color="#cc1111", markersize=6, zorder=6, label="start (0.5, 1.0, 0)")

    style_axes(ax,
        "50 noisy trajectories from (0.5, 1.0, 0)\n"
        r"$R_1 \rightarrow R_2 \rightarrow R_3$,  avoid $R_4$")
    ax.legend(fontsize=8, loc="lower right")
    fig.tight_layout()
    fig.savefig("figure2_7.png", dpi=150)
    print("Saved figure2_7.png")

except FileNotFoundError:
    print("trajectories2_fig7.csv not found — run automata2.exe first.")

plt.show()
