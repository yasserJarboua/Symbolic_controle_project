// explicit_controller.cpp — Algorithm 1 on the explicit ring abstraction.
//
// The bodies follow Task/controller.cpp line for line; only the abstraction
// type changes (RingAbstraction instead of BoxAbstraction).

#include "explicit_controller.hpp"
#include <stdexcept>

PredecessorResult controllablePredecessor(const RingAbstraction& abs,
                                          const StateSet& target,
                                          const StateSet& domain) {
    if (abs.VALID.empty())
        throw std::invalid_argument("controllablePredecessor: abstraction not built (call build() first)");

    PredecessorResult result;
    std::vector<int64_t> succs;                       // reusable buffer

    for (State s : domain) {
        if (s <= 0 || s > abs.nCells) continue;       // skip HORS / out of range

        std::vector<Action> winning;                  // inputs with g(s,u) ⊆ target
        for (int u = 0; u < abs.nU; ++u) {
            abs.successeurs(s, u, succs);
            if (succs.empty()) continue;              // disabled input

            bool allInTarget = true;
            for (int64_t succ : succs) {
                if (succ == RingGrid::HORS || target.find(succ) == target.end()) {
                    allInTarget = false;
                    break;
                }
            }
            if (allInTarget) winning.push_back(u);
        }

        if (!winning.empty()) {
            result.states.insert(s);
            result.allowedActions[s] = std::move(winning);
        }
    }
    return result;
}

SafetyResult synthesizeSafety(const RingAbstraction& abs, const StateSet& safe) {
    if (abs.VALID.empty())
        throw std::invalid_argument("synthesizeSafety: abstraction not built (call build() first)");

    SafetyResult result;
    result.iterations = 0;

    // R_0 = safe (without HORS and out-of-range indices)
    StateSet current;
    for (State s : safe)
        if (s > 0 && s <= abs.nCells) current.insert(s);

    while (true) {
        result.iterations++;
        // Pre(R_k) restricted to R_k ⊆ safe, so safe ∩ Pre(R_k) = pre.states
        PredecessorResult pre = controllablePredecessor(abs, current, current);

        StateSet next;
        for (State s : pre.states)
            if (safe.count(s)) next.insert(s);

        if (next.size() == current.size() && next == current) {
            // Fixed point: R* = R_k, and pre.allowedActions is H of Theorem 2.
            result.winningSet     = std::move(current);
            result.allowedActions = std::move(pre.allowedActions);
            break;
        }
        current = std::move(next);
    }
    return result;
}

StateSet fullSafeSet(const RingGrid& G) {
    StateSet s;
    s.reserve((size_t)G.num_cells);
    for (int64_t c = 1; c <= G.num_cells; ++c) s.insert(c);
    return s;
}
