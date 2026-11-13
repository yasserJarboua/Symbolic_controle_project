#pragma once
// automaton_controller.hpp — Automaton-based controller synthesis (§2.2.2)
//
// Paper: "Approches symboliques pour le contrôle des systèmes non linéaires"
//        Girard, Meyer, Saoud — Techniques de l'Ingénieur S7467 v1 (2024)
//
// §2.2.2 reduces the automaton spec to a reachability problem on the
// PRODUCT (extended) model  ξ̃ = (ψ, ξ) ∈ Ψ × Ξ:
//
//   extended transition:  g̃((ψ,ξ), σ)  =  { (δ(ψ, l(ξ')), ξ') | ξ' ∈ g(ξ,σ) }
//   goal set:             S̃_A           =  Ψ_f × Ξ
//
// Algorithm 2 (reachability) is then run on this extended model.
// The initial winning set Q₀ is recovered via  Q₀ = { ξ | (δ(ψ_init,l(ξ)), ξ) ∈ winning }.
//
// Extended state encoding:  encodeExt(ψ, ξ) = ψ*(nCells+1) + ξ
//   ξ = 0 is "hors" (outside grid) — excluded from the domain.

#include "controller.hpp"
#include "transition.hpp"
#include <functional>
#include <unordered_set>
#include <unordered_map>
#include <vector>

// ──────────────────────────────────────────────────────────────
//  Finite automaton A  (§2.2.2, equation after the example box)
//
//  States are numbered 0..num_states-1.
//  Labels are numbered 0..num_labels-1.
//  delta[ψ][label] = next ψ, or -1 when the transition leads to a
//                    dead (sink) state from which Ψ_f is unreachable.
// ──────────────────────────────────────────────────────────────
struct FiniteAutomaton {
    int  num_states;
    int  initial_state;             // ψ_init  (0-based)
    int  num_labels;
    std::vector<bool>              is_final;  // is_final[ψ] true iff ψ ∈ Ψ_f
    std::vector<std::vector<int>>  delta;     // delta[ψ][label] → next ψ or -1
};

// Extended state  (ψ, ξ)  packed as a single int64
using ExtState = int64_t;

inline ExtState encodeExt(int psi, State xi, int64_t stride) {
    return (int64_t)psi * stride + xi;
}
inline int   extPsi(ExtState e, int64_t stride) { return (int)(e / stride); }
inline State extXi (ExtState e, int64_t stride) { return (State)(e % stride); }

// ──────────────────────────────────────────────────────────────
//  Result of automaton-based synthesis
// ──────────────────────────────────────────────────────────────
struct AutomatonResult {
    // All winning extended states (Ψ_f × Ξ  ∪  computed predecessors)
    std::unordered_set<ExtState>         winning;
    // Policy: for each non-goal winning state, one witnessing action
    std::unordered_map<ExtState, Action> policy;
    // Q₀: original symbolic states from which the spec can be satisfied
    //     Q₀ = { ξ | (δ(ψ_init, l(ξ)), ξ) ∈ winning }
    StateSet                             initial_winning;
    int                                  iterations;
};

// ──────────────────────────────────────────────────────────────
//  Main synthesis function
//
//  label_fn:  maps a 1-based symbolic state ξ to a label in [0, num_labels).
//             Must be defined for all ξ ∈ [1, nCells].
//             Return -1 to indicate a "dead/sink" label (automaton transitions
//             to no valid state) — useful e.g. for states outside all regions
//             when the automaton has no self-loop on "nothing".
// ──────────────────────────────────────────────────────────────
AutomatonResult synthesizeAutomaton(
    const BoxAbstraction& abs,
    const FiniteAutomaton& aut,
    const std::function<int(State)>& label_fn);
