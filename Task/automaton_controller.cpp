
#include "automaton_controller.hpp"
#include <stdexcept>


AutomatonResult synthesizeAutomaton(
    const BoxAbstraction& abs,
    const FiniteAutomaton& aut,
    const std::function<int(State)>& label_fn)
{
    if (abs.LO.empty())
        throw std::invalid_argument("synthesizeAutomaton: build() not called");

    const int64_t stride = abs.nCells + 1;
    const int     nPsi   = aut.num_states;

    AutomatonResult result;
    result.iterations = 0;

    std::unordered_set<ExtState> current;
    current.reserve((size_t)nPsi * (size_t)abs.nCells / 4);

    for (int psi = 0; psi < nPsi; ++psi) {
        if (!aut.is_final[psi]) continue;
        for (State xi = 1; xi <= abs.nCells; ++xi)
            current.insert(encodeExt(psi, xi, stride));
    }

    std::vector<int> succs;

    while (true) {
        result.iterations++;
        std::unordered_set<ExtState> new_states;

        for (State xi = 1; xi <= abs.nCells; ++xi) {
            for (int u = 0; u < abs.nU; ++u) {

                abs.successeurs(xi, u, succs);
                if (succs.empty()) continue;

                bool hors = false;
                for (int s : succs) { if (s == 0) { hors = true; break; } }
                if (hors) continue;

                for (int psi = 0; psi < nPsi; ++psi) {
                    ExtState ext = encodeExt(psi, xi, stride);

                    if (current.count(ext) || new_states.count(ext)) continue;

                    bool all_ok = true;
                    for (int xip : succs) {
                        int lbl  = label_fn((State)xip);
                        int psip = (lbl >= 0) ? aut.delta[psi][lbl] : -1;
                        if (psip < 0 || !current.count(encodeExt(psip, xip, stride))) {
                            all_ok = false;
                            break;
                        }
                    }

                    if (all_ok) {
                        new_states.insert(ext);
                        result.policy[ext] = u;
                    }
                }
            }
        }

        if (new_states.empty()) break;

        for (ExtState e : new_states) current.insert(e);
    }

    result.winning = current;

    for (State xi = 1; xi <= abs.nCells; ++xi) {
        int lbl  = label_fn(xi);
        if (lbl < 0) continue;
        int psi0 = aut.delta[aut.initial_state][lbl];
        if (psi0 >= 0 && result.winning.count(encodeExt(psi0, xi, stride)))
            result.initial_winning.insert(xi);
    }

    return result;
}
