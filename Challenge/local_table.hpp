#pragma once
// local_table.hpp — The abstraction: one local transition table.
//
// CELLS. The cells form a partition of [17, 22] (disjoint, half-open):
//
//   cell k = [17 + 0.5(k−1), 17 + 0.5k[   for k = 1..9,   cell 10 = [21.5, 22]
//
// so every temperature belongs to exactly one cell (see cellOfTemperature in
// ring_model.hpp).
//
// Room i's next temperature depends only on (T_{i−1}, T_i, T_{i+1}, u_i).
// For a triple of cells (a, b, c) and a local input k, the exact reachable
// set of the room is (monotone system, article §1.1.3):
//
//   [ f(lower corner of a,b,c ; u_k) ,  f(upper corner of a,b,c ; u_k) [
//
// open at the top because the upper corner does not belong to half-open cells
// (it is closed only for the triple (10, 10, 10)),
//
// and the local successor is the range of cells this interval touches, or OUT
// if it leaves [17, 22]. The global transition function of the symbolic model
// (article equations (3)–(4)) is the PRODUCT of these local ranges:
//
//   g(ξ, σ) = G_1 × … × G_N        G_i = delta[ξ_{i−1}][ξ_i][ξ_{i+1}][σ_i]
//           ∋ HORS                 if some G_i is OUT
//
// So this 10 × 10 × 10 × 3 table IS the whole abstraction, for every N.

#include <cstdint>
#include <iosfwd>
#include "ring_model.hpp"

// ──────────────────────────────────────────────────────────────
//  LocalEntry — successor of one room for one (triple, input)
// ──────────────────────────────────────────────────────────────
struct LocalEntry {
    int8_t lo  = 0;      // first successor cell (1..kND), meaningless if out
    int8_t hi  = 0;      // last successor cell  (1..kND), meaningless if out
    bool   out = true;   // true: the room may leave [Tmin, Tmax] → successor HORS
};

// ──────────────────────────────────────────────────────────────
//  LocalTable — delta[a−1][b−1][c−1][k] for cells a, b, c in 1..kND
// ──────────────────────────────────────────────────────────────
struct LocalTable {
    LocalEntry delta[kND][kND][kND][kNU];
    bool       built = false;
    double     buildSeconds = 0;   // time of the last buildLocalTable (one run)
};

// Builds the table: 2 exact evaluations per entry (6000 in total).
// Throws if the parameters are not finalized or the system is not monotone.
LocalTable buildLocalTable(const RingParams& p);

// Same as buildLocalTable but writes into an existing table (no copy);
// used to time the abstraction precisely.
void buildLocalTableInto(const RingParams& p, LocalTable& L);

// Table lookup with 1-based cells: (left a, self b, right c, input k).
inline const LocalEntry& localSuccessor(const LocalTable& L, int a, int b, int c, int k) {
    return L.delta[a - 1][b - 1][c - 1][k];
}

// Prints every entry of the table (debugging / report appendix).
void printLocalTable(const LocalTable& L, const RingParams& p, std::ostream& os);
