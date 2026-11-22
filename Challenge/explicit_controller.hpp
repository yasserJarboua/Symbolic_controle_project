#pragma once
// explicit_controller.hpp — Algorithm 1 on the explicit model, reusing Task's types.
//
// The result structs and type aliases come straight from the Task project
// (State, Action, StateSet, PredecessorResult, SafetyResult). The functions
// below are overloads of Task's controllablePredecessor / synthesizeSafety for
// RingAbstraction, with the same algorithm (article Equation (8), Algorithm 1,
// Theorem 2). They do not modify anything in Task/.
//
// Purpose: the classical (monolithic) synthesis on N = 3, 4, 5, to set beside
// the factored result.

#include "../Task/controller.hpp"
#include "ring_abstraction.hpp"

// Pre(target) ∩ domain = { ξ ∈ domain | ∃σ : g(ξ,σ) ≠ ∅ and g(ξ,σ) ⊆ target }
// with every witnessing joint input.                              (Equation (8))
PredecessorResult controllablePredecessor(const RingAbstraction& abs,
                                          const StateSet& target,
                                          const StateSet& domain);

// R_0 = safe, R_{k+1} = safe ∩ Pre(R_k) until R_{k+1} = R_k;
// returns R* and, for every ξ ∈ R*, all inputs keeping g(ξ,σ) ⊆ R*.
//                                                     (Algorithm 1 + Theorem 2)
SafetyResult synthesizeSafety(const RingAbstraction& abs, const StateSet& safe);

// Q_s = {1, …, 10^N}: every grid cell.
StateSet fullSafeSet(const RingGrid& G);
