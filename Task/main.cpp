#include "automaton_controller.hpp"
#include <iostream>
#include <fstream>
#include <random>
#include <cmath>

int main() {
    Grid   grid;
    Inputs inputs;

    BoxAbstraction abs(grid, inputs);
    std::cout << "Building abstraction (" << abs.nCells << " cells) ...\n";
    abs.build();
    std::cout << "Done.\n";

    FiniteAutomaton aut;
    aut.num_states    = 5;
    aut.initial_state = 0;
    aut.num_labels    = 5;
    aut.is_final      = {false, false, false, true, false};
    aut.delta = {
        {0, 1, 2, 0,  4},
        {1, 1, 4,  3,  4},
        {2, 4, 2,  3,  4},
        {3, 3, 3,  3,  3},
        {4, 4, 4,  4,  4},
    };

    struct Region { double x1lo,x1hi, x2lo,x2hi; };
    const Region R[4] = {
        {4.0, 5.0,  8.5, 9.5},
        {8.5, 9.5,  2.0, 3.0},
        {2.0, 3.0,  0.5, 1.5},
        {3.0, 7.0,  3.0, 7.0},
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

    std::cout << "Synthesizing automaton-based controller ...\n";
    AutomatonResult res = synthesizeAutomaton(abs, aut, label_fn);
    std::cout << "Done in " << res.iterations << " iteration(s).\n";
    std::cout << "Winning extended states : " << res.winning.size()       << "\n";
    std::cout << "Initial winning Q0      : " << res.initial_winning.size() << "\n";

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

            int lbl = label_fn(xi);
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

    std::mt19937 rng(42);

    auto traj1 = simulate(0.5, 4.5, 0.0, 300, 0.0, rng);
    auto traj2 = simulate(0.5, 4.0, 0.0, 300, 0.0, rng);
    std::cout << "Traj1 length: " << traj1.size() << "  Traj2 length: " << traj2.size() << "\n";

    {
        std::ofstream f("trajectories_fig6.csv");
        f << "traj_id,x1,x2,theta\n";
        for (auto& p : traj1) f << "1," << p[0] << "," << p[1] << "," << p[2] << "\n";
        for (auto& p : traj2) f << "2," << p[0] << "," << p[1] << "," << p[2] << "\n";
    }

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
