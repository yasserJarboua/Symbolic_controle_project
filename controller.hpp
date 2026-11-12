#pragma once

#include "abstraction.hpp"

#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// States are Grid cell indices; actions are Inputs indices.
using State = std::int64_t;
using Action = int;
using StateSet = std::unordered_set<State>;
using ActionMap = std::unordered_map<State, std::vector<Action>>;

// Equation (8): predecessor states and every action witnessing membership.
// These structs contain data only; synthesis is implemented by free functions.
struct PredecessorResult {
    StateSet states;
    ActionMap allowedActions;
};

// Algorithm 1 and Theorem 2: maximal controlled invariant subset of safe.
struct SafetyResult {
    StateSet winningStates;

    // All actions that preserve safety.
    ActionMap allowedActions;
};

// Algorithm 2 and Theorem 4: states from which goal is guaranteed reachable.
struct ReachabilityResult {
    StateSet winningStates;

    // One action guaranteeing progress for each winning non-goal state.
    std::unordered_map<State, Action> policy;

    // Maximum guaranteed steps to reach a target (zero for goal states).
    std::unordered_map<State, int> rank;
};

// Call abstraction.build() before these functions. Its Grid, Inputs and tables
// must remain alive and unchanged for the duration of each call.
// grid.hors is always losing; specification indices outside the grid are ignored.

// domain intersect Pre(target), where Pre is the paper's equation (8):
// exists action: successors are nonempty and every successor belongs to target.
PredecessorResult controllablePredecessor(
    const BoxAbstraction& abstraction,
    const StateSet& target,
    const StateSet& domain
);

// R_0 = safe; R_(k+1) = safe intersect Pre(R_k), until a fixed point.
SafetyResult synthesizeSafety(
    const BoxAbstraction& abstraction,
    const StateSet& safe
);

// R_0 = goal intersect domain;
// R_(k+1) = R_k union (domain intersect Pre(R_k)), until a fixed point.
// With domain = all grid cells this is Algorithm 2; restricting domain also
// requires the trajectory to remain in domain until it first reaches goal.
// Reaching goal completes the objective; remaining there is not required.
ReachabilityResult synthesizeReachability(
    const BoxAbstraction& abstraction,
    const StateSet& goal,
    const StateSet& domain
);
