#include "Controller.hpp"

#include <stdexcept>
#include <utility>

Controller::Controller(SymbolicModel model) : model_(std::move(model)) {
    if (!model_.successors) {
        throw std::invalid_argument("A transition function is required");
    }
    states_.insert(model_.states.begin(), model_.states.end());
    if (states_.size() != model_.states.size()) {
        throw std::invalid_argument("State identifiers must be unique");
    }
    const std::unordered_set<Action> actionSet(model_.actions.begin(), model_.actions.end());
    if (actionSet.size() != model_.actions.size()) {
        throw std::invalid_argument("Action identifiers must be unique");
    }
}

bool Controller::guarantees(State state, Action action,
                            const StateSet& target) const {
    // Do not assume the transition function is deterministic.
    const std::vector<State> next = model_.successors(state, action);
    if (next.empty()) return false; // Disabled actions cannot win.
    for (State successor : next) {
        if (!states_.count(successor)) {
            throw std::runtime_error("Transition leaves the model's state set");
        }
        if (!target.count(successor)) return false;
    }
    return true;
}

StateSet Controller::controllablePredecessor(const StateSet& target,
                                             const StateSet& domain) const {
    StateSet result;
    for (State state : model_.states) {
        if (!domain.count(state)) continue;
        for (Action action : model_.actions) {
            if (guarantees(state, action, target)) {
                result.insert(state);
                break; // Existence of one safe action is enough.
            }
        }
    }
    return result;
}

SafetyResult Controller::synthesizeSafety(const StateSet& safe) const {
    SafetyResult result;
    // Initial candidates = safe states of the model.
    for (State state : model_.states) {
        if (safe.count(state)) result.winningStates.insert(state);
    }

    // Remove states with no action that preserves the current candidates.
    while (true) {
        StateSet next = controllablePredecessor(result.winningStates,
                                                 result.winningStates);
        if (next == result.winningStates) break;
        result.winningStates = std::move(next);
    }

    // Extract ALL winning actions (Theorem 2).
    for (State state : model_.states) {
        if (!result.winningStates.count(state)) continue;
        for (Action action : model_.actions) {
            if (guarantees(state, action, result.winningStates)) {
                result.allowedActions[state].push_back(action);
            }
        }
    }
    return result;
}

ReachabilityResult Controller::synthesizeReachability(const StateSet& goal,
                                                       const StateSet& domain) const {
    ReachabilityResult result;
    for (State state : model_.states) {
        if (goal.count(state) && domain.count(state)) {
            result.winningStates.insert(state);
            result.rank[state] = 0;
        }
    }

    int layer = 0;
    while (true) {
        std::unordered_map<State, Action> newlyWinning;
        for (State state : model_.states) {
            if (!domain.count(state) || result.winningStates.count(state)) continue;
            for (Action action : model_.actions) {
                if (guarantees(state, action, result.winningStates)) {
                    newlyWinning.emplace(state, action);
                    break;
                }
            }
        }
        if (newlyWinning.empty()) break;

        ++layer;
        // Commit only AFTER the whole iteration so ranks strictly decrease.
        for (const auto& [state, action] : newlyWinning) {
            result.winningStates.insert(state);
            result.policy[state] = action;
            result.rank[state] = layer;
        }
    }
    return result;
}

