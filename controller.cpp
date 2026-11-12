#include "controller.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace {

void validateAbstraction(const BoxAbstraction& abstraction) {
    const Grid& grid = abstraction.G;
    const Inputs& inputs = abstraction.U;
    if (grid.numCells <= 0 || inputs.num_inputs <= 0 ||
        abstraction.nCells != grid.numCells ||
        abstraction.nU != inputs.num_inputs) {
        throw std::invalid_argument("Abstraction dimensions must match Grid and Inputs");
    }

    const auto maxSize = std::numeric_limits<std::size_t>::max();
    if (static_cast<std::uint64_t>(grid.numCells) >
        maxSize / static_cast<std::size_t>(inputs.num_inputs) / 3) {
        throw std::invalid_argument("Abstraction dimensions are too large");
    }
    const auto pairs = static_cast<std::size_t>(grid.numCells) * inputs.num_inputs;
    if (abstraction.VALID.size() != pairs ||
        abstraction.LO.size() != pairs * 3 ||
        abstraction.HI.size() != pairs * 3) {
        throw std::invalid_argument("Call BoxAbstraction::build() before controller synthesis");
    }
}

bool contains(const Grid& grid, State state) {
    return state >= 0 && state < grid.numCells && state != grid.hors;
}

StateSet gridStates(const Grid& grid, const StateSet& candidates) {
    StateSet result;
    for (State state : candidates) {
        if (contains(grid, state)) result.insert(state);
    }
    return result;
}

bool guarantees(const BoxAbstraction& abstraction, State state, Action action,
                const StateSet& target, std::vector<State>& successors) {
    abstraction.successeurs(state, action, successors);
    if (successors.empty()) return false; // Disabled actions cannot win.
    for (State successor : successors) {
        // The outside state is losing, even if the caller includes it in target.
        if (!contains(abstraction.G, successor) || !target.count(successor)) return false;
    }
    return true;
}

} // namespace

PredecessorResult controllablePredecessor(const BoxAbstraction& abstraction,
                                          const StateSet& target,
                                          const StateSet& domain) {
    validateAbstraction(abstraction);
    PredecessorResult result;
    // Reuse one buffer for all state/action pairs; do not expand a transition map.
    std::vector<State> successors;
    for (State state : domain) {
        if (!contains(abstraction.G, state)) continue;
        for (Action action = 0; action < abstraction.U.num_inputs; ++action) {
            if (guarantees(abstraction, state, action, target, successors)) {
                result.states.insert(state);
                result.allowedActions[state].push_back(action);
            }
        }
    }
    return result;
}

SafetyResult synthesizeSafety(const BoxAbstraction& abstraction, const StateSet& safe) {
    validateAbstraction(abstraction);
    SafetyResult result;
    const StateSet safeStates = gridStates(abstraction.G, safe);
    result.winningStates = safeStates;

    // Algorithm 1 (printed p. 7): R_(k+1) = safe intersect Pre(R_k).
    while (true) {
        PredecessorResult predecessor = controllablePredecessor(
            abstraction, result.winningStates, safeStates);
        if (predecessor.states == result.winningStates) {
            // Theorem 2 (printed p. 8): all actions keeping successors in R_*.
            result.allowedActions = std::move(predecessor.allowedActions);
            return result;
        }
        result.winningStates = std::move(predecessor.states);
    }
}

ReachabilityResult synthesizeReachability(const BoxAbstraction& abstraction,
                                          const StateSet& goal,
                                          const StateSet& domain) {
    validateAbstraction(abstraction);
    ReachabilityResult result;
    StateSet remaining = gridStates(abstraction.G, domain);
    for (State state : goal) {
        if (remaining.erase(state)) {
            result.winningStates.insert(state);
            result.rank[state] = 0;
        }
    }

    int layer = 0;
    // Algorithm 2 (printed p. 9): R_(k+1) = R_k union Pre(R_k), within domain.
    while (true) {
        // Only inspect states not already winning. Witnesses are computed
        // against the previous R_k, before adding any states from this layer.
        PredecessorResult predecessor = controllablePredecessor(
            abstraction, result.winningStates, remaining);
        if (predecessor.states.empty()) break;

        ++layer;
        for (State state : predecessor.states) {
            // Theorem 4: choose an action whose successors have smaller ranks.
            result.policy[state] = predecessor.allowedActions.at(state).front();
            result.rank[state] = layer;
        }
        for (State state : predecessor.states) {
            result.winningStates.insert(state);
            remaining.erase(state);
        }
    }
    return result;
}

