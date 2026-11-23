#pragma once
// safety_controller.hpp — Safety synthesis on the local-table abstraction.
//
// Algorithm 1 of the article:  R_0 = Q_s,  R_{k+1} = Q_s ∩ Pre(R_k).
// Here Q_s = {1..kND}^N (every grid cell; HORS is the only unsafe state).
//
// KEY LEMMA. When R is a product set R_1 × … × R_N,
//
//   ξ ∈ Pre(R) ⇔ ∃σ ∀i : G_i(σ_i) ⊆ R_i ⇔ ∀i ∃σ_i : G_i(σ_i) ⊆ R_i
//
// because σ_i appears only in room i's condition. So the search over the 3^N
// joint inputs becomes N independent searches over 3 values, and they only
// depend on the triple (ξ_{i−1}, ξ_i, ξ_{i+1}).
//
// FIRST ITERATION. R_0 = Q_s is a product set. For every triple (a, b, c):
//
//   mask(a, b, c) = { k : delta[a][b][c][k] is not OUT }
//   Pre(R_0)      = { ξ : mask(ξ_{i−1}, ξ_i, ξ_{i+1}) ≠ ∅ for every i }
//
// If no triple has an empty mask, Pre(R_0) = R_0: the fixed point is reached
// after ONE iteration, R* = Q_s (100 % controllable) for EVERY N ≥ 3, and the
// most permissive controller of Theorem 2 splits room by room:
//
//   H(ξ) = mask(ξ_N, ξ_1, ξ_2) × mask(ξ_1, ξ_2, ξ_3) × … × mask(ξ_{N−1}, ξ_N, ξ_1)
//
// It is decentralised: heater i only needs the cells of rooms i−1, i, i+1.
//
// LIMIT. If some triple has an empty mask, R_1 is no longer a product set and
// the lemma cannot be applied again: `full` is false and a monolithic
// synthesis over all 10^N states would be needed instead.

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "local_table.hpp"

// ──────────────────────────────────────────────────────────────
//  SafetyResult — plain data
// ──────────────────────────────────────────────────────────────
struct SafetyResult {
    // mask[a−1][b−1][c−1]: bit k set ⇔ input k keeps the room inside [17, 22]
    uint8_t mask[kND][kND][kND] = {};
    bool    full = false;                          // every triple has an allowed input
    int     iterations = 0;                        // iterations of Algorithm 1
    std::vector<std::array<int, 3>> blockedTriples; // triples with an empty mask
    double  synthSeconds = 0;                      // time of the last synthesis (one run)
};

// Algorithm 1 on the local-table model (one pass over the 1000 triples).
SafetyResult synthesizeSafety(const LocalTable& L);

// Same, writing into an existing result (no copy); used for timing.
void synthesizeSafetyInto(const LocalTable& L, SafetyResult& R);

// Mask of a triple of 1-based cells.
inline uint8_t localMask(const SafetyResult& R, int a, int b, int c) {
    return R.mask[a - 1][b - 1][c - 1];
}

// Fraction of the 10^N states whose every cyclic triple has an allowed input
// (= |R_1| / 10^N), computed exactly for any N with a transfer matrix:
//   M[(a,b),(b,c)] = 1 if mask(a,b,c) ≠ ∅,   |R_1| = trace(M^N).
// When `full` is true this is |R*| / 10^N = 1.
// N is 64-bit: any N from 3 up to 18,446,744,073,709,551,615.
long double controllableFraction(const SafetyResult& R, uint64_t N);

// Writes the controller (1000 lines "a b c : allowed heater levels") to a text file.
bool exportController(const SafetyResult& R, const RingParams& p, const std::string& file);
