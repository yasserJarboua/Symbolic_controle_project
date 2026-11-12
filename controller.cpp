// controller.cpp — Implementation of symbolic controller synthesis.
//
// Plain free functions, no OOP. Uses structs from controller.hpp and
// the BoxAbstraction transition system from abstraction.hpp.
//
// Paper reference:
//   "Approches symboliques pour le contrôle des systèmes non linéaires"
//   Girard, Meyer, Saoud — S7467 v1 (2024)
//
//   Controllable predecessor  →  Equation (8),  PDF page 8
//   Safety fixed point         →  Algorithm 1,   PDF page 8
//   Permitted safety actions   →  Theorem 2,     PDF page 9
//   Reachability fixed point   →  Algorithm 2,   PDF page 10
//   Reachability policy        →  Theorem 4,     PDF page 10

#include "controller.hpp"
#include "transition.hpp"
#include <stdexcept>

// ──────────────────────────────────────────────────────────────
//  Controllable Predecessor  —  Equation (8)
//
//  Pre(target) ∩ domain = { ξ ∈ domain |
//      ∃ σ ∈ U :  Post(ξ,σ) ≠ ∅  ∧  Post(ξ,σ) ⊆ target }
//
//  An action whose successor set includes cell 0 (hors / outside)
//  can never satisfy Post ⊆ target because 0 is never in target.
// ──────────────────────────────────────────────────────────────
PredecessorResult controllablePredecessor(const BoxAbstraction& abs,
                                         const StateSet& target,
                                         const StateSet& domain)
{
    if (abs.LO.empty())
        throw std::invalid_argument(
            "controllablePredecessor: abstraction not built (call build() first)");

    PredecessorResult result;
    std::vector<int> succs;          // reusable buffer for successors

    // Iterate over every cell in the domain
    for (State s : domain) {
        if (s <= 0 || s > abs.nCells)
            continue;                // skip hors and out-of-range indices

        std::vector<Action> winning;  // actions that keep all successors in target

        for (int u = 0; u < abs.nU; ++u) {
            abs.successeurs(s, u, succs);

            // Skip if the action is disabled (Post is empty)
            // or if any successor is hors (cell 0) or outside target
            if (succs.empty())
                continue;

            bool allInTarget = true;
            for (int succ : succs) {
                if (succ == (int)Grid::HORS || target.find((State)succ) == target.end()) {
                    allInTarget = false;
                    break;
                }
            }

            if (allInTarget) {
                winning.push_back(u);
            }
        }

        // State s is a controllable predecessor if at least one action works
        if (!winning.empty()) {
            result.states.insert(s);
            result.allowedActions[s] = std::move(winning);
        }
    }

    return result;
}

// ──────────────────────────────────────────────────────────────
//  Safety Synthesis  —  Algorithm 1 + Theorem 2
//
//  R₀ = safe
//  R_{k+1} = safe ∩ Pre(R_k)
//  Repeat until R_{k+1} = R_k  (fixed point).
//
//  Returns the maximal controlled-invariant subset of safe,
//  together with the set of actions preserving it for each state.
// ──────────────────────────────────────────────────────────────
SafetyResult synthesizeSafety(const BoxAbstraction& abs,
                              const StateSet& safe)
{
    if (abs.LO.empty())
        throw std::invalid_argument(
            "synthesizeSafety: abstraction not built (call build() first)");

    SafetyResult result;
    result.iterations = 0;

    // R₀ = safe  (remove hors and out-of-range entries)
    StateSet current;
    for (State s : safe) {
        if (s > 0 && s <= abs.nCells)
            current.insert(s);
    }

    // Fixed-point iteration
    for (;;) {
        result.iterations++;

        // Compute Pre(current) restricted to current (domain = current for safety)
        PredecessorResult pre = controllablePredecessor(abs, current, current);

        // R_{k+1} = safe ∩ Pre(R_k)
        // Since current ⊆ safe at every step, and Pre is restricted to current,
        // the intersection safe ∩ Pre(R_k) is simply pre.states
        // (Pre already restricts domain to current ⊆ safe).
        StateSet next;
        for (State s : pre.states) {
            // Intersection with safe (should always hold, but be explicit)
            if (safe.count(s))
                next.insert(s);
        }

        // Check for fixed point
        if (next.size() == current.size() && next == current) {
            // Fixed point reached — record results
            result.winningSet = std::move(current);
            result.allowedActions = std::move(pre.allowedActions);
            break;
        }

        current = std::move(next);
    }

    return result;
}

// ──────────────────────────────────────────────────────────────
//  Reachability Synthesis  —  Algorithm 2 + Theorem 4
//
//  R₀ = goal ∩ domain
//  R_{k+1} = R_k ∪ (domain ∩ Pre(R_k))
//  Repeat until R_{k+1} = R_k  (fixed point).
//
//  Policy (Theorem 4):
//    For ξ ∈ R_k \ R_{k-1}, pick any σ with Post(ξ,σ) ⊆ R_{k-1}.
//    Goal states (rank 0) need no action.
//    rank(ξ) = k guarantees reaching goal in at most k steps.
// ──────────────────────────────────────────────────────────────
ReachabilityResult synthesizeReachability(const BoxAbstraction& abs,
                                         const StateSet& goal,
                                         const StateSet& domain)
{
    if (abs.LO.empty())
        throw std::invalid_argument(
            "synthesizeReachability: abstraction not built (call build() first)");

    ReachabilityResult result;
    result.iterations = 0;

    // R₀ = goal ∩ domain
    StateSet current;
    for (State s : goal) {
        if (s > 0 && s <= abs.nCells && domain.count(s))
            current.insert(s);
    }

    // Goal states have rank 0 and no policy entry
    for (State s : current) {
        result.rank[s] = 0;
    }

    // Fixed-point iteration
    for (;;) {
        result.iterations++;

        // Compute Pre(current) restricted to domain
        PredecessorResult pre = controllablePredecessor(abs, current, domain);

        // R_{k+1} = R_k ∪ (domain ∩ Pre(R_k))
        StateSet next = current;  // start with R_k
        StateSet newStates;       // track states added in this layer

        for (State s : pre.states) {
            // domain ∩ Pre(R_k): pre is already restricted to domain
            if (current.find(s) == current.end()) {
                // This is a new state (in R_k+1 \ R_k)
                next.insert(s);
                newStates.insert(s);
            }
        }

        // Assign rank and policy to newly added states (Theorem 4)
        for (State s : newStates) {
            result.rank[s] = result.iterations;  // rank = k (iteration number)

            // Pick the first witnessing action (any one with Post ⊆ R_{k-1} = current)
            const auto& actions = pre.allowedActions.at(s);
            result.policy[s] = actions.front();
        }

        // Check for fixed point
        if (next.size() == current.size()) {
            // No new states were added — fixed point reached
            result.winningSet = std::move(next);
            break;
        }

        current = std::move(next);
    }

    return result;
}
