#pragma once
// matrix_free.hpp — Monolithic Algorithm 1 over all 10^N states, without storing transitions.
//
// This engine enumerates every symbolic state, as a classical monolithic
// approach would, but never stores the transition function: the successor box
// of (ξ, σ) is read from the local table when needed. The only large array is
// the current set R_k, one bit per state (10^N / 8 bytes: 125 MB at N = 9,
// 1.25 GB at N = 10, 12.5 GB at N = 11).
//
// Each pass computes R_{k+1} = Q_s ∩ Pre(R_k):
//
//   * FAST PATH, when R_k is still the whole grid (first pass):
//       g(ξ,σ) ⊆ Q_s ⇔ no room is OUT, and σ_i can be chosen per room,
//       so ξ ∈ Pre(Q_s) ⇔ every cyclic triple of ξ has a non-OUT input.
//       Cost: N table lookups per state.
//
//   * GENERAL PATH, otherwise: for every joint input (pruned per room to the
//       non-OUT inputs) enumerate the successor box and test each cell in R_k.
//       Exponential in N per state; only practical for small N.
//
// Removals are applied in place, in parallel (OpenMP). For a greatest fixed
// point this is sound: a state removed against a smaller set than R_k is
// also outside R*. On the competition instance the first pass removes
// nothing, so the result is exactly Algorithm 1 with one iteration.

#include <atomic>
#include <cstdint>
#include <memory>
#include "local_table.hpp"

// ──────────────────────────────────────────────────────────────
//  BitStateSet — one bit per symbolic state (0-based index)
// ──────────────────────────────────────────────────────────────
struct BitStateSet {
    int64_t n = 0;                                    // number of states
    int64_t nWords = 0;                               // number of 64-bit words
    std::unique_ptr<std::atomic<uint64_t>[]> words;   // atomic: parallel removals

    BitStateSet(int64_t n_, bool value);

    bool    test(int64_t i) const {
        return (words[i >> 6].load(std::memory_order_relaxed) >> (i & 63)) & 1u;
    }
    int64_t count() const;
    double  megabytes() const { return nWords * 8.0 / 1048576.0; }
};

// ──────────────────────────────────────────────────────────────
//  MatrixFreeResult — plain data
// ──────────────────────────────────────────────────────────────
struct MatrixFreeResult {
    int     N = 0;
    int64_t total = 0;            // 10^N
    int64_t controllable = 0;     // |R*|
    int     passes = 0;           // iterations of Algorithm 1
    bool    fastPathOnly = true;  // true if the general path was never needed
    double  seconds = 0;          // T_ctrl
    double  bitsetMB = 0;
};

// Largest N accepted (memory of the bitset).
constexpr int kMatrixFreeMaxN = 11;

// Runs Algorithm 1 from R_0 = Q_s on the N-room ring. threads <= 0: default.
MatrixFreeResult synthesizeSafetyMatrixFree(const LocalTable& L, int N, int threads);
