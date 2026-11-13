// automaton_controller.cpp — Automaton-based controller synthesis (§2.2.2)
//
// Paper: "Approches symboliques pour le contrôle des systèmes non linéaires"
//        Girard, Meyer, Saoud — Techniques de l'Ingénieur S7467 v1 (2024)
//
// §2.2.2  Spécifications basées sur des automates
//   Theorem 5  +  Algorithm 2 applied to the extended model (Equation 15)

#include "automaton_controller.hpp"
#include <stdexcept>

// ──────────────────────────────────────────────────────────────
//  Extended controllable predecessor  (Equation 8 on the product model)
//
//  Pre_ext(R, domain) = { (ψ,ξ) ∈ domain |
//      ∃σ : Post(ξ,σ) ≠ ∅  ∧  Post(ξ,σ) ⊆ grid  ∧
//           ∀ξ' ∈ Post(ξ,σ):  (δ(ψ, l(ξ')), ξ') ∈ R }
//
//  An action is rejected when:
//    - any ξ' is 0 (hors / outside the grid), or
//    - δ(ψ, l(ξ')) = -1 (dead automaton transition), or
//    - the resulting extended successor is not in R.
// ──────────────────────────────────────────────────────────────

AutomatonResult synthesizeAutomaton(
    const BoxAbstraction& abs,
    const FiniteAutomaton& aut,
    const std::function<int(State)>& label_fn)
{
    if (abs.LO.empty())
        throw std::invalid_argument("synthesizeAutomaton: build() not called");

    const int64_t stride = abs.nCells + 1; // ξ ∈ {0..nCells}; 0 = hors
    const int     nPsi   = aut.num_states;

    AutomatonResult result;
    result.iterations = 0;

    // ── R₀ = Ψ_f × Ξ  (goal: any valid cell paired with a final aut state) ──
    std::unordered_set<ExtState> current;
    current.reserve((size_t)nPsi * (size_t)abs.nCells / 4);

    for (int psi = 0; psi < nPsi; ++psi) {
        if (!aut.is_final[psi]) continue;
        for (State xi = 1; xi <= abs.nCells; ++xi)
            current.insert(encodeExt(psi, xi, stride));
    }

    std::vector<int> succs; // reusable successor buffer

    // ── Fixed-point: R_{k+1} = R_k ∪ Pre_ext(R_k)  (Algorithm 2) ──────────
    while (true) {
        result.iterations++;
        std::unordered_set<ExtState> new_states;

        for (State xi = 1; xi <= abs.nCells; ++xi) {
            for (int u = 0; u < abs.nU; ++u) {

                abs.successeurs(xi, u, succs);
                if (succs.empty()) continue;

                // Reject the action if any symbolic successor leaves the grid
                bool hors = false;
                for (int s : succs) { if (s == 0) { hors = true; break; } }
                if (hors) continue;

                // For each automaton state ψ, test whether (ψ,ξ) is a predecessor
                for (int psi = 0; psi < nPsi; ++psi) {
                    ExtState ext = encodeExt(psi, xi, stride);

                    // Skip states already won or found this iteration
                    if (current.count(ext) || new_states.count(ext)) continue;

                    // Check: for ALL successors ξ', the extended successor
                    //        (δ(ψ, l(ξ')), ξ') must be in R_k = current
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
                        result.policy[ext] = u; // one witnessing action is enough
                    }
                }
            }
        }

        if (new_states.empty()) break; // fixed point reached

        for (ExtState e : new_states) current.insert(e);
    }

    result.winning = current;

    // ── Q₀: initial symbolic states from which the spec is satisfiable ──────
    // Q₀ = { ξ | (δ(ψ_init, l(ξ)), ξ) ∈ winning }   (§2.2.2 after Theorem 5)
    for (State xi = 1; xi <= abs.nCells; ++xi) {
        int lbl  = label_fn(xi);
        if (lbl < 0) continue;
        int psi0 = aut.delta[aut.initial_state][lbl];
        if (psi0 >= 0 && result.winning.count(encodeExt(psi0, xi, stride)))
            result.initial_winning.insert(xi);
    }

    return result;
}
