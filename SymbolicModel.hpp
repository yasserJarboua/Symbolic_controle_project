
#pragma once

#include <functional>
#include <vector>

// Identifiers of symbolic states and actions.
using State = int;
using Action = int;

struct SymbolicModel {
    // All symbolic states.
    std::vector<State> states;

    // All symbolic actions.
    std::vector<Action> actions;

    // Delta(state, action):
    // returns every possible successor state.
    std::function<std::vector<State>(State, Action)> successors;
};
