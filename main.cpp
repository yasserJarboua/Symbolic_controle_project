#include "automaton_controller.hpp"
#include <iostream>

int main() {
    // ── Build the symbolic abstraction ──────────────────────────────────────
    Grid   grid;   // default: [0,10]^2 × [-π,π], 100×100×30 cells
    Inputs inputs; // default: v ∈ [0.25,1], ω ∈ [-1,1], 3×5 samples

    BoxAbstraction abs(grid, inputs);
    std::cout << "Building abstraction (" << abs.nCells << " cells) ...\n";
    abs.build();
    std::cout << "Done.\n";

    // ── Finite automaton (§2.2.2 / §3.1 spec) ───────────────────────────────
    // Spec: "Go to R1 or R2 (not both), then R3, while always avoiding R4."
    // States: a=0 (init), b=1 (visited R1), c=2 (visited R2), d=3 (final), e=4 (sink)
    // Labels: 0=none, 1=R1, 2=R2, 3=R3, 4=R4
    FiniteAutomaton aut;
    aut.num_states    = 5;
    aut.initial_state = 0;
    aut.num_labels    = 5;
    aut.is_final      = {false, false, false, true, false};
    //                   label: 0  1  2  3   4
    aut.delta = {
        {0, 1, 2, -1,  4},  // a: none→a, R1→b, R2→c, R3→dead, R4→e(sink)
        {1, 1, 1,  3,  4},  // b: none→b, R1→b, R2→b, R3→d,    R4→e
        {2, 2, 2,  3,  4},  // c: none→c, R1→c, R2→c, R3→d,    R4→e
        {3, 3, 3,  3,  3},  // d (final): stay
        {4, 4, 4,  4,  4},  // e (sink):  stay
    };

    // ── Regions (Table 2 of the paper) ──────────────────────────────────────
    // R1 = [4,5] × [8.5,9.5],  R2 = [8.5,9.5] × [2,3]
    // R3 = [2,3] × [0.5,1.5],  R4 = [3,7] × [3,7]
    // θ spans [-π,π] for all regions.
    struct Region { double x1lo,x1hi, x2lo,x2hi; };
    const Region R[4] = {
        {4.0, 5.0,  8.5, 9.5},  // R1
        {8.5, 9.5,  2.0, 3.0},  // R2
        {2.0, 3.0,  0.5, 1.5},  // R3
        {3.0, 7.0,  3.0, 7.0},  // R4
    };

    // Label function: maps a 1-based symbolic state to 0..4
    auto label_fn = [&](State xi) -> int {
        if (xi <= 0 || xi > abs.nCells) return 0;
        auto idx = abs.cellule(xi);        // (i0, i1, i2) in grid
        double cx = grid.lo[0] + (idx[0] + 0.5) * grid.cell_size[0];
        double cy = grid.lo[1] + (idx[1] + 0.5) * grid.cell_size[1];
        for (int r = 0; r < 4; ++r)
            if (cx >= R[r].x1lo && cx <= R[r].x1hi &&
                cy >= R[r].x2lo && cy <= R[r].x2hi)
                return r + 1; // 1=R1, 2=R2, 3=R3, 4=R4
        return 0; // none of the regions
    };

    // ── Synthesize controller ────────────────────────────────────────────────
    std::cout << "Synthesizing automaton-based controller ...\n";
    AutomatonResult res = synthesizeAutomaton(abs, aut, label_fn);
    std::cout << "Done in " << res.iterations << " iteration(s).\n";
    std::cout << "Winning extended states : " << res.winning.size()       << "\n";
    std::cout << "Initial winning Q0      : " << res.initial_winning.size() << "\n";

    return 0;
}
