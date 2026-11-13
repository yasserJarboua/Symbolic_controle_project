#include "automaton_controller.hpp"
#include <iostream>
#include <fstream>
#include <random>
#include <cmath>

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

    // ── Closed-loop simulation ───────────────────────────────────────────────
    const int64_t stride = abs.nCells + 1;

    // Returns trajectory as list of {x1, x2, theta} points.
    // Automaton state ψ is updated each step by reading the current cell's label.
    // Stops when: final aut state reached, no policy, outside grid, or max_steps.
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

            int lbl = label_fn(xi);
            if (lbl < 0) break;
            int psi_new = aut.delta[psi][lbl];
            if (psi_new < 0) break;
            psi = psi_new;

            if (aut.is_final[psi]) break; // goal reached; last recorded point is in R3

            ExtState ext = encodeExt(psi, xi, stride);
            auto it = res.policy.find(ext);
            if (it == res.policy.end()) break; // outside winning set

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

    std::mt19937 rng(42);

    // Figure 6 — two clean trajectories
    auto traj1 = simulate(0.5, 4.5, 0.0, 300, 0.0, rng);
    auto traj2 = simulate(0.5, 4.0, 0.0, 300, 0.0, rng);
    std::cout << "Traj1 length: " << traj1.size() << "  Traj2 length: " << traj2.size() << "\n";

    {
        std::ofstream f("trajectories_fig6.csv");
        f << "traj_id,x1,x2,theta\n";
        for (auto& p : traj1) f << "1," << p[0] << "," << p[1] << "," << p[2] << "\n";
        for (auto& p : traj2) f << "2," << p[0] << "," << p[1] << "," << p[2] << "\n";
    }

    // Figure 7 — 50 noisy trajectories from (6.8, 9, 0)
    {
        std::ofstream f("trajectories_fig7.csv");
        f << "traj_id,x1,x2,theta\n";
        for (int t = 0; t < 50; ++t) {
            auto traj = simulate(6.8, 9.0, 0.0, 300, BoxAbstraction::WMAX, rng);
            for (auto& p : traj)
                f << (t + 1) << "," << p[0] << "," << p[1] << "," << p[2] << "\n";
        }
    }

    std::cout << "Trajectories written to trajectories_fig6.csv and trajectories_fig7.csv\n";
    return 0;
}
