
#pragma once

#include "SymbolicModel.hpp"

#include <unordered_map>
#include <unordered_set>
#include <vector>

using StateSet = std::unordered_set<State>;

// Result of safety synthesis.
struct SafetyResult {
    StateSet winningStates;

    // All actions that preserve safety.
    std::unordered_map<State, std::vector<Action>> allowedActions;
};

// Result of reachability synthesis.
struct ReachabilityResult {
    StateSet winningStates;

    // One action guaranteeing progress.
    std::unordered_map<State, Action> policy;

    // Maximum guaranteed steps to reach a target.
    std::unordered_map<State, int> rank;
};

class Controller {
public:
    explicit Controller(SymbolicModel model);

    // Compute states with an action whose
    // successors all belong to target.
    StateSet controllablePredecessor(
        const StateSet& target,
        const StateSet& domain
    ) const;

    // Algorithm 1: Safety synthesis.
    SafetyResult synthesizeSafety(
        const StateSet& safe
    ) const;

    // Algorithm 2: Reachability synthesis.
    ReachabilityResult synthesizeReachability(
        const StateSet& goal,
        const StateSet& domain
    ) const;

private:
    SymbolicModel model_;
    StateSet states_;

    // Check whether all possible successors
    // belong to the target set.
    bool guarantees(
        State state,
        Action action,
        const StateSet& target
    ) const;
};
