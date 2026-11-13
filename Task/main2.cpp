#include "automaton_controller.hpp"
#include <iostream>
#include <fstream>
#include <random>
#include <cmath>

int main() {
    // ── Build the symbolic abstraction ──────────────────────────────────────
    Grid   grid;    // [0,10]^2 × [-π,π], 100×100×30 cells
    Inputs inputs;  // v ∈ [0.25,1], ω ∈ [-1,1], 3×5 samples

    BoxAbstraction abs(grid, inputs);
    std::cout << "Building abstraction (" << abs.nCells << " cells) ...\n";
    abs.build();
    std::cout << "Done.\n";

    // ── Finite automaton — SEQUENTIAL spec ──────────────────────────────────
    // Spec: "Visit R1 FIRST, then R2, then reach R3, while always avoiding R4."
    //       (Strictly ordered checkpoints — different from the paper's R1 xor R2 spec.)
    //
    // States:
    //   0 = init (nothing visited yet)
    //   1 = R1 visited, waiting for R2
    //   2 = R1 + R2 visited, waiting for R3
    //   3 = final (R3 reached after R1 and R2)
    //   4 = sink  (R4 touched — unsafe)
    //
    // Labels: 0=none  1=R1  2=R2  3=R3  4=R4
    //
    //  Key differences from the paper:
    //    • Visiting R2 before R1 resets nothing (stays in state 0).
    //    • Visiting R3 before completing the chain resets nothing (stays).
    //    • Only after visiting R1 does R2 advance the automaton.
    //    • Only after visiting R2 does R3 finalize.
    FiniteAutomaton aut;
    aut.num_states    = 5;
    aut.initial_state = 0;
    aut.num_labels    = 5;
    aut.is_final      = {false, false, false, true, false};
    //              label:  0  1  2  3  4
    aut.delta = {
        {0, 1, 0, 0, 4},  // 0 (init):       none→0, R1→1, R2→0, R3→0, R4→sink
        {1, 1, 2, 1, 4},  // 1 (R1 done):    none→1, R1→1, R2→2, R3→1, R4→sink
        {2, 2, 2, 3, 4},  // 2 (R1+R2 done): none→2, R1→2, R2→2, R3→final, R4→sink
        {3, 3, 3, 3, 3},  // 3 (final):      stay
        {4, 4, 4, 4, 4},  // 4 (sink):       stay
    };

    // ── Regions ─────────────────────────────────────────────────────────────
    // R1 = top-left waypoint    [0.5, 1.5] × [8.5, 9.5]
    // R2 = top-right waypoint   [8.5, 9.5] × [8.5, 9.5]
    // R3 = bottom-center goal   [4.5, 5.5] × [0.5, 1.5]
    // R4 = central obstacle     [2.0, 8.0] × [3.0, 7.0]
    //
    // The obstacle leaves four corridors:
    //   left  (x1 < 2),  right  (x1 > 8),
    //   bottom (x2 < 3), top   (x2 > 7)
    struct Region { double x1lo, x1hi, x2lo, x2hi; };
    const Region R[4] = {
        {0.5, 1.5,  8.5, 9.5},  // R1
        {8.5, 9.5,  8.5, 9.5},  // R2
        {4.5, 5.5,  0.5, 1.5},  // R3
        {2.0, 8.0,  3.0, 7.0},  // R4
    };

    auto label_fn = [&](State xi) -> int {
        if (xi <= 0 || xi > abs.nCells) return 0;
        auto idx = abs.cellule(xi);
        double cx = grid.lo[0] + (idx[0] + 0.5) * grid.cell_size[0];
        double cy = grid.lo[1] + (idx[1] + 0.5) * grid.cell_size[1];
        for (int r = 0; r < 4; ++r)
            if (cx >= R[r].x1lo && cx <= R[r].x1hi &&
                cy >= R[r].x2lo && cy <= R[r].x2hi)
                return r + 1;
        return 0;
    };

    // ── Synthesize ──────────────────────────────────────────────────────────
    std::cout << "Synthesizing sequential controller (R1 -> R2 -> R3) ...\n";
    AutomatonResult res = synthesizeAutomaton(abs, aut, label_fn);
    std::cout << "Done in " << res.iterations << " iteration(s).\n";
    std::cout << "Winning extended states : " << res.winning.size()         << "\n";
    std::cout << "Initial winning Q0      : " << res.initial_winning.size() << "\n";

    // ── Closed-loop simulation ───────────────────────────────────────────────
    const int64_t stride = abs.nCells + 1;

    auto simulate = [&](double x1, double x2, double theta,
                        int max_steps, double dist_w, std::mt19937& rng)
        -> std::vector<std::array<double, 3>>
    {
        std::vector<std::array<double, 3>> traj;
        traj.push_back({x1, x2, theta});

        int psi = aut.initial_state;
        std::uniform_real_distribution<double> wdist(-dist_w, dist_w);

        for (int step = 0; step < max_steps; ++step) {
            State xi = grid.cellIndex({x1, x2, theta});
            if (xi == Grid::HORS) break;

            int lbl     = label_fn(xi);
            if (lbl < 0) break;
            int psi_new = aut.delta[psi][lbl];
            if (psi_new < 0) break;
            psi = psi_new;

            if (aut.is_final[psi]) break;

            ExtState ext = encodeExt(psi, xi, stride);
            auto it = res.policy.find(ext);
            if (it == res.policy.end()) break;

            auto u = inputs.concretisation(it->second);

            x1    += BoxAbstraction::T * u[0] * std::cos(theta) + wdist(rng);
            x2    += BoxAbstraction::T * u[0] * std::sin(theta) + wdist(rng);
            theta += BoxAbstraction::T * u[1]                   + wdist(rng);

            while (theta >  PI) theta -= 2.0 * PI;
            while (theta < -PI) theta += 2.0 * PI;

            traj.push_back({x1, x2, theta});
        }
        return traj;
    };

    std::mt19937 rng(123);

    // Figure 6 — two clean trajectories from the left and right corridors
    auto traj1 = simulate(0.5, 4.5, 0.0, 400, 0.0, rng);  // left corridor, facing right
    auto traj2 = simulate(9.5, 4.5, 3.14159, 400, 0.0, rng); // right corridor, facing left

    std::cout << "Traj1 length: " << traj1.size()
              << "  Traj2 length: " << traj2.size() << "\n";

    if (traj1.size() <= 1)
        std::cout << "Warning: traj1 initial state not in winning set.\n";
    if (traj2.size() <= 1)
        std::cout << "Warning: traj2 initial state not in winning set.\n";

    {
        std::ofstream f("trajectories2_fig6.csv");
        f << "traj_id,x1,x2,theta\n";
        for (auto& p : traj1) f << "1," << p[0] << "," << p[1] << "," << p[2] << "\n";
        for (auto& p : traj2) f << "2," << p[0] << "," << p[1] << "," << p[2] << "\n";
    }

    // Figure 7 — 50 noisy trajectories from bottom center
    {
        std::ofstream f("trajectories2_fig7.csv");
        f << "traj_id,x1,x2,theta\n";
        for (int t = 0; t < 50; ++t) {
            auto traj = simulate(0.5, 1.0, 0.0, 400, BoxAbstraction::WMAX, rng);
            for (auto& p : traj)
                f << (t + 1) << "," << p[0] << "," << p[1] << "," << p[2] << "\n";
        }
    }

    std::cout << "Trajectories written to trajectories2_fig6.csv / trajectories2_fig7.csv\n";
    return 0;
}
