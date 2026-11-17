"""Plot the mission automaton defined in main.cpp.

Requires matplotlib. Run without arguments to display the graph, or use
--save to create automaton.png alongside this script.
"""

import argparse
import re
from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.patches import Circle, FancyArrowPatch
from matplotlib.path import Path as ArrowPath


STATE_NAMES = "abcde"
POSITIONS = [(1.35, 0.0), (4.3, 1.45), (4.3, -1.45), (7.25, 0.0), (4.3, 0.0)]
LOOP_DIRECTIONS = [(0, 1), (0, 1), (0, -1), (1, 0), (1, 0)]
LABEL_OFFSETS = {
    (0, 1): (-0.10, 0.18), (0, 2): (-0.10, -0.18), (0, 4): (0, 0.17),
    (1, 3): (0.10, 0.18), (2, 3): (0.10, -0.18),
    (1, 4): (-0.33, 0), (2, 4): (-0.33, 0),
}
RADIUS = 0.29
INK = "#233754"
ACCEPT = "#1a694c"
SINK = "#a33832"


def read_automaton(source_path):
    """Read the C++ initializers. Comments may still describe an older table."""
    source = re.sub(r"//[^\n]*|/\*.*?\*/", "", source_path.read_text(encoding="utf-8"),
                    flags=re.DOTALL)
    table = re.search(r"\baut\.delta\s*=\s*\{(.*?)\}\s*;", source, re.DOTALL)
    initial = re.search(r"\baut\.initial_state\s*=\s*(\d+)\s*;", source)
    final = re.search(r"\baut\.is_final\s*=\s*\{([^{}]*)\}\s*;", source)
    if not (table and initial and final):
        raise ValueError("Could not find the automaton initializers in main.cpp.")

    rows = re.findall(r"\{([^{}]*)\}", table[1])
    transitions = [[int(value) for value in row.split(",")] for row in rows]
    final_flags = [value.strip() for value in final[1].split(",")]
    if (len(transitions) != 5 or any(len(row) != 5 for row in transitions)
            or any(target not in range(5) for row in transitions for target in row)
            or int(initial[1]) not in range(5) or len(final_flags) != 5
            or any(flag not in ("true", "false") for flag in final_flags)):
        raise ValueError("Expected a complete five-state, five-label automaton.")

    return transitions, int(initial[1]), [flag == "true" for flag in final_flags]


def self_loop(center, direction):
    x, y = center
    dx, dy = direction

    def point(outward, sideways):
        return x + outward * dx - sideways * dy, y + outward * dy + sideways * dx

    return ArrowPath(
        [point(0.20, 0.22), point(1.05, 0.50), point(1.05, -0.50), point(0.20, -0.22)],
        [ArrowPath.MOVETO, ArrowPath.CURVE4, ArrowPath.CURVE4, ArrowPath.CURVE4],
    )


def draw_automaton(transitions, initial, finals):
    fig, ax = plt.subplots(figsize=(10, 6.5))
    fig.subplots_adjust(left=0.02, right=0.98, bottom=0.13, top=0.85)
    fig.text(0.5, 0.95, "Mission automaton", ha="center", color=INK,
             fontsize=22, fontweight="bold")
    fig.text(0.5, 0.895, "Visit exactly one of R1 and R2, then reach R3 while avoiding R4",
             ha="center", color=INK, fontsize=11)
    fig.text(0.5, 0.09, "Labels   0 = none   |   1 = R1   |   2 = R2   |   3 = R3   |   4 = R4",
             ha="center", color=INK, fontsize=10)
    fig.text(0.5, 0.05, "a  Start     b  Visited R1     c  Visited R2     d  Accepted     e  Sink",
             ha="center", color=INK, fontsize=10)
    ax.set(xlim=(0.0, 8.75), ylim=(-2.62, 2.62), aspect="equal")
    ax.set_axis_off()

    nodes = []
    colors = []
    for state, (name, position) in enumerate(zip(STATE_NAMES, POSITIONS)):
        if finals[state]:
            color, fill = ACCEPT, "#ecf7f1"
        elif all(target == state for target in transitions[state]):
            color, fill = SINK, "#fcefed"
        else:
            color, fill = INK, "#eef3fa"
        node = Circle(position, RADIUS, facecolor=fill, edgecolor=color, lw=1.7, zorder=3)
        ax.add_patch(node)
        nodes.append(node)
        colors.append(color)
        if finals[state]:
            ax.add_patch(Circle(position, RADIUS - 0.065, fill=False, edgecolor=color,
                                lw=1.1, zorder=4))
        ax.text(*position, name, ha="center", va="center", color=color,
                fontsize=14, fontweight="bold", zorder=5)

    arrow_style = dict(arrowstyle="-|>", mutation_scale=13, linewidth=1.45, zorder=2)
    ax.add_patch(FancyArrowPatch((0.30, 0.0), POSITIONS[initial], patchB=nodes[initial],
                                 color=INK, **arrow_style))

    for start, row in enumerate(transitions):
        labels_by_target = {}
        for label, target in enumerate(row):
            labels_by_target.setdefault(target, []).append(label)

        x0, y0 = POSITIONS[start]
        for target, labels in labels_by_target.items():
            color = colors[target]
            label_text = "0–4" if len(labels) == 5 else ", ".join(map(str, labels))
            if target == start:
                dx, dy = LOOP_DIRECTIONS[start]
                arrow = FancyArrowPatch(path=self_loop((x0, y0), (dx, dy)),
                                        color=color, **arrow_style)
                label_x, label_y = x0 + 1.05 * dx, y0 + 1.05 * dy
            else:
                x1, y1 = POSITIONS[target]
                arrow = FancyArrowPatch((x0, y0), (x1, y1), patchA=nodes[start],
                                        patchB=nodes[target], color=color, **arrow_style)
                ox, oy = LABEL_OFFSETS.get((start, target), (0, 0.17))
                label_x, label_y = (x0 + x1) / 2 + ox, (y0 + y1) / 2 + oy
            ax.add_patch(arrow)
            ax.text(label_x, label_y, label_text, color=color, ha="center", va="center",
                    fontsize=10, bbox=dict(facecolor="white", edgecolor="none", pad=1),
                    zorder=6)

    return fig


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--save", action="store_true", help="Create automaton.png and exit.")
    args = parser.parse_args()
    directory = Path(__file__).resolve().parent

    try:
        fig = draw_automaton(*read_automaton(directory / "main.cpp"))
        if args.save:
            output = directory / "automaton.png"
            with output.open("xb") as image:
                fig.savefig(image, format="png", dpi=180)
            print(f"Saved {output}")
        else:
            plt.show()
    except FileExistsError:
        parser.exit(1, "automaton.png already exists. Move it before exporting again.\n")
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
