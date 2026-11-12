#pragma once
// controller.hpp — Symbolic controller synthesis (safety & reachability).
//
// Plain structs + free functions — no OOP, no classes with methods.
// Follows the paper:
//   "Approches symboliques pour le contrôle des systèmes non linéaires"
//   Girard, Meyer, Saoud — Techniques de l'Ingénieur S7467 v1 (2024)
//
// Controllable predecessor  →  Equation (8),  PDF page 8
// Safety fixed point         →  Algorithm 1,   PDF page 8
// Permitted safety actions   →  Theorem 2,     PDF page 9
// Reachability fixed point   →  Algorithm 2,   PDF page 10
//   + policy extraction       →  Theorem 4,     PDF page 10
//
// All cell indices are 1-based (paper convention).  0 = hors / outside grid.

#include <cstdint>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <stdexcept>

// Forward declarations
struct BoxAbstraction;

// ──────────────────────────────────────────────────────────────
//  Type aliases
// ──────────────────────────────────────────────────────────────
using State    = int64_t;          // 1-based cell index (0 = hors)
using Action   = int;              // input index 0..nU-1
using StateSet = std::unordered_set<State>;

// ──────────────────────────────────────────────────────────────
//  Result structs (plain data, no member functions)
// ──────────────────────────────────────────────────────────────

// Result of the controllable predecessor operator
struct PredecessorResult {
    StateSet                                       states;          // cells in Pre(target) ∩ domain
    std::unordered_map<State, std::vector<Action>>  allowedActions;  // witnessing actions per state
};

// Result of the safety synthesis (Algorithm 1 + Theorem 2)
struct SafetyResult {
    StateSet                                       winningSet;      // maximal controlled-invariant subset of safe
    std::unordered_map<State, std::vector<Action>>  allowedActions;  // actions that keep the system inside winningSet
    int                                            iterations;      // number of fixed-point iterations
};

// Result of the reachability synthesis (Algorithm 2 + Theorem 4)
struct ReachabilityResult {
    StateSet                                       winningSet;      // all states from which the goal is reachable
    std::unordered_map<State, Action>               policy;          // one action per non-goal winning state
    std::unordered_map<State, int>                  rank;            // rank(s) = max transitions to reach goal
    int                                            iterations;      // number of fixed-point iterations
};

// ──────────────────────────────────────────────────────────────
//  Free-function declarations
// ──────────────────────────────────────────────────────────────

// Controllable predecessor — Equation (8)
// Pre(target) = { s ∈ domain | ∃ u : Post(s,u) ≠ ∅  ∧  Post(s,u) ⊆ target }
PredecessorResult controllablePredecessor(const BoxAbstraction& abs,
                                         const StateSet& target,
                                         const StateSet& domain);

// Safety synthesis — Algorithm 1 + Theorem 2
// Fixed point:  R₀ = safe,  R_{k+1} = safe ∩ Pre(R_k)
SafetyResult synthesizeSafety(const BoxAbstraction& abs,
                              const StateSet& safe);

// Reachability synthesis — Algorithm 2 + Theorem 4
// Fixed point:  R₀ = goal ∩ domain,  R_{k+1} = R_k ∪ (domain ∩ Pre(R_k))
ReachabilityResult synthesizeReachability(const BoxAbstraction& abs,
                                         const StateSet& goal,
                                         const StateSet& domain);
