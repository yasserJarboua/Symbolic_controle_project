#include "controller.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>

namespace {

Grid smallGrid(const std::array<int, 3>& dimensions) {
    Grid grid;
    grid.n = dimensions;
    grid.numCells = 1;
    for (int d = 0; d < 3; ++d) {
        grid.eta[d] = (grid.hi[d] - grid.lo[d]) / grid.n[d];
        grid.numCells *= grid.n[d];
    }
    grid.hors = grid.numCells;
    return grid;
}

void emptyTransitions(BoxAbstraction& abstraction) {
    const auto pairs = static_cast<std::size_t>(abstraction.nCells) * abstraction.nU;
    abstraction.LO.assign(pairs * 3, 0);
    abstraction.HI.assign(pairs * 3, 0);
    abstraction.VALID.assign(pairs, 0);
}

void transition(BoxAbstraction& abstraction, State state, Action action,
                const std::array<int, 3>& lo, const std::array<int, 3>& hi) {
    const auto pair = static_cast<std::size_t>(state) * abstraction.nU + action;
    abstraction.VALID[pair] = 1;
    for (int d = 0; d < 3; ++d) {
        abstraction.LO[pair * 3 + d] = static_cast<std::int16_t>(lo[d]);
        abstraction.HI[pair * 3 + d] = static_cast<std::int16_t>(hi[d]);
    }
}

void testSynthesis() {
    Grid grid = smallGrid({6, 1, 1});
    Inputs inputs;
    BoxAbstraction abstraction(grid, inputs);
    emptyTransitions(abstraction);
    transition(abstraction, 0, 0, {0, 0, 0}, {0, 0, 0});
    transition(abstraction, 0, 1, {0, 0, 0}, {0, 0, 0});
    transition(abstraction, 1, 0, {0, 0, 0}, {0, 0, 0});
    transition(abstraction, 2, 0, {0, 0, 0}, {1, 0, 0});
    transition(abstraction, 3, 0, {3, 0, 0}, {3, 0, 0});
    transition(abstraction, 4, 0, {5, 0, 0}, {5, 0, 0});
    // A valid flag with an empty successor box still cannot win.
    transition(abstraction, 5, 0, {1, 0, 0}, {0, 0, 0});

    const StateSet domain{0, 1, 2, 3, 4, 5, grid.hors, -1, 100};
    const auto predecessor = controllablePredecessor(abstraction, {0}, domain);
    assert(predecessor.states == StateSet({0, 1}));
    assert(predecessor.allowedActions.size() == 2);
    assert(predecessor.allowedActions.at(0) == std::vector<Action>({0, 1}));
    assert(predecessor.allowedActions.at(1) == std::vector<Action>({0}));
    const auto largerTarget = controllablePredecessor(abstraction, {0, 1}, domain);
    assert(largerTarget.states == StateSet({0, 1, 2}));
    assert(largerTarget.allowedActions.at(2) == std::vector<Action>({0}));
    const auto outsideTarget = controllablePredecessor(abstraction, {grid.hors}, domain);
    assert(outsideTarget.states.empty());
    assert(outsideTarget.allowedActions.empty());

    const auto safety = synthesizeSafety(abstraction, domain);
    assert(safety.winningStates == StateSet({0, 1, 2, 3}));
    assert(safety.allowedActions.size() == 4);
    assert(safety.allowedActions.at(0) == std::vector<Action>({0, 1}));
    for (State state : StateSet{1, 2, 3}) {
        assert(safety.allowedActions.at(state) == std::vector<Action>({0}));
    }
    assert(synthesizeSafety(abstraction, {1, 2}).winningStates.empty());
    assert(synthesizeSafety(abstraction, {}).winningStates.empty());

    const auto reachability = synthesizeReachability(abstraction, {0, grid.hors}, domain);
    assert(reachability.winningStates == StateSet({0, 1, 2}));
    assert(reachability.rank.at(0) == 0);
    assert(reachability.rank.at(1) == 1);
    assert(reachability.rank.at(2) == 2);
    assert(reachability.policy.size() == 2);
    assert(reachability.policy.at(1) == 0);
    assert(reachability.policy.at(2) == 0);
    std::vector<State> successors;
    for (const auto& [state, action] : reachability.policy) {
        abstraction.successeurs(state, action, successors);
        for (State successor : successors) {
            assert(reachability.rank.at(successor) < reachability.rank.at(state));
        }
    }
    assert(synthesizeReachability(abstraction, {0}, {0, 2}).winningStates == StateSet({0}));
    assert(synthesizeReachability(abstraction, {0}, {1, 2}).winningStates.empty());
    assert(synthesizeReachability(abstraction, {}, domain).winningStates.empty());
    assert(synthesizeReachability(abstraction, {0}, {}).winningStates.empty());
}

void testProgressAction() {
    Grid grid = smallGrid({3, 1, 1});
    Inputs inputs;
    BoxAbstraction abstraction(grid, inputs);
    emptyTransitions(abstraction);
    // Action zero becomes admissible only after state 1 is added to the winning
    // set. Choosing it then would loop forever instead of reaching goal zero.
    transition(abstraction, 1, 0, {1, 0, 0}, {1, 0, 0});
    transition(abstraction, 1, 1, {0, 0, 0}, {0, 0, 0});
    transition(abstraction, 2, 0, {1, 0, 0}, {1, 0, 0});

    const auto predecessor = controllablePredecessor(abstraction, {0}, {1, 2});
    assert(predecessor.states == StateSet({1}));
    assert(predecessor.allowedActions.at(1) == std::vector<Action>({1}));

    const auto reachability = synthesizeReachability(abstraction, {0}, {0, 1, 2});
    assert(reachability.winningStates == StateSet({0, 1, 2}));
    assert(reachability.policy.at(1) == 1);
    assert(reachability.policy.at(2) == 0);
    assert(reachability.rank.at(0) == 0);
    assert(reachability.rank.at(1) == 1);
    assert(reachability.rank.at(2) == 2);

    // Goal zero has no enabled action: reaching it still completes reachability,
    // but it cannot support an infinite safe trajectory.
    assert(!reachability.policy.count(0));
    const auto terminalGoal = synthesizeReachability(abstraction, {0}, {0});
    assert(terminalGoal.winningStates == StateSet({0}));
    assert(terminalGoal.rank.at(0) == 0);
    assert(terminalGoal.policy.empty());
    const auto safety = synthesizeSafety(abstraction, {0, 1, 2});
    assert(safety.winningStates == StateSet({1, 2}));
    assert(safety.allowedActions.at(1) == std::vector<Action>({0}));
    assert(synthesizeSafety(abstraction, {0}).winningStates.empty());
}

void testAngularWrap() {
    Grid grid = smallGrid({1, 1, 4});
    Inputs inputs;
    BoxAbstraction abstraction(grid, inputs);
    emptyTransitions(abstraction);
    transition(abstraction, 0, 0, {0, 0, -1}, {0, 0, 0});
    assert(controllablePredecessor(abstraction, {3}, {0}).states.empty());
    assert(controllablePredecessor(abstraction, {0, 3}, {0}).states == StateSet({0}));
}

void testValidation() {
    Grid grid = smallGrid({2, 1, 1});
    Inputs inputs;
    BoxAbstraction abstraction(grid, inputs);
    bool rejected = false;
    try {
        controllablePredecessor(abstraction, {0}, {0});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);

    emptyTransitions(abstraction);
    abstraction.nU += 1;
    rejected = false;
    try {
        synthesizeSafety(abstraction, {0});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    assert(rejected);
}

void testBuiltAbstraction() {
    Grid grid = smallGrid({10, 10, 8});
    Inputs inputs;
    BoxAbstraction abstraction(grid, inputs);
    abstraction.build();

    const State state = abstraction.flat(5, 5, 4);
    std::vector<State> successors;
    abstraction.successeurs(state, 0, successors);
    assert(!successors.empty());
    const StateSet target(successors.begin(), successors.end());
    assert(!target.count(grid.hors));
    const auto predecessor = controllablePredecessor(abstraction, target, {state});
    assert(predecessor.states == StateSet({state}));
    assert(!predecessor.allowedActions.at(state).empty());
    assert(predecessor.allowedActions.at(state).front() == 0);

    // Moving left from the left boundary leaves the grid for every input.
    const State boundary = abstraction.flat(0, 5, 0);
    StateSet all;
    for (State cell = 0; cell <= grid.hors; ++cell) all.insert(cell);
    assert(controllablePredecessor(abstraction, all, {boundary}).states.empty());
    const auto command = inputs.concretisation(0);
    assert(command[0] == inputs.lo[0] && command[1] == inputs.lo[1]);
}

} // namespace

int main() {
    testSynthesis();
    testProgressAction();
    testAngularWrap();
    testValidation();
    testBuiltAbstraction();
    std::cout << "Controller tests passed\n";
}
