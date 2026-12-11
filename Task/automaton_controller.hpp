#pragma once

#include "controller.hpp"
#include "transition.hpp"
#include <functional>
#include <unordered_set>
#include <unordered_map>
#include <vector>

struct FiniteAutomaton {
    int  num_states;
    int  initial_state;
    int  num_labels;
    std::vector<bool>              is_final;
    std::vector<std::vector<int>>  delta;
};

using ExtState = int64_t;

inline ExtState encodeExt(int psi, State xi, int64_t stride) {
    return (int64_t)psi * stride + xi;
}
inline int   extPsi(ExtState e, int64_t stride) { return (int)(e / stride); }
inline State extXi (ExtState e, int64_t stride) { return (State)(e % stride); }

struct AutomatonResult {
    std::unordered_set<ExtState>         winning;
    std::unordered_map<ExtState, Action> policy;
    StateSet                             initial_winning;
    int                                  iterations;
};

AutomatonResult synthesizeAutomaton(
    const BoxAbstraction& abs,
    const FiniteAutomaton& aut,
    const std::function<int(State)>& label_fn);
