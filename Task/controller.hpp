#pragma once

#include <cstdint>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <stdexcept>

struct BoxAbstraction;

using State    = int64_t;
using Action   = int;
using StateSet = std::unordered_set<State>;


struct PredecessorResult {
    StateSet                                       states;
    std::unordered_map<State, std::vector<Action>>  allowedActions;
};

struct SafetyResult {
    StateSet                                       winningSet;
    std::unordered_map<State, std::vector<Action>>  allowedActions;
    int                                            iterations;
};

struct ReachabilityResult {
    StateSet                                       winningSet;
    std::unordered_map<State, Action>               policy;
    std::unordered_map<State, int>                  rank;
    int                                            iterations;
};


PredecessorResult controllablePredecessor(const BoxAbstraction& abs,
                                         const StateSet& target,
                                         const StateSet& domain);

SafetyResult synthesizeSafety(const BoxAbstraction& abs,
                              const StateSet& safe);

ReachabilityResult synthesizeReachability(const BoxAbstraction& abs,
                                         const StateSet& goal,
                                         const StateSet& domain);
