#pragma once
// ring_abstraction.hpp — Explicit (monolithic) abstraction of the ring, for small N.
//
// Same interface as BoxAbstraction in Task/transition.hpp, so the safety
// algorithm of Task/controller.cpp applies unchanged:
//
//   nCells, nU                  number of grid cells and of joint inputs
//   LO, HI                      successor box, per (cell, input, room)
//   VALID                       false if some room leaves [17, 22] (successor HORS)
//   build()                     fills the tables
//   successeurs(c, k, out)      enumerates g(c, k)
//
// The tables are filled from the local table: entry (cell, input, room i) is
// delta[ξ_{i−1}][ξ_i][ξ_{i+1}][σ_i]. The model is therefore the same as the
// factored one, only stored explicitly: nCells · nU · (2N + 1) bytes, i.e.
// ~240 MB at N = 5 and ~9 GB at N = 6. This engine is for cross-checking the
// factored result on small N, not for scaling.

#include <cstdint>
#include <stdexcept>
#include <vector>
#include "local_table.hpp"
#include "ring_grid.hpp"

struct RingAbstraction {
    static constexpr int MAX_N = 5;      // memory limit of the explicit tables

    const RingGrid&   G;
    const RingInputs& U;
    const LocalTable& L;
    int     N;
    int64_t nCells;                      // 10^N
    int     nU;                          // 3^N

    std::vector<int8_t>  LO, HI;         // size nCells · nU · N   (1-based cells)
    std::vector<uint8_t> VALID;          // size nCells · nU

    RingAbstraction(const RingGrid& g, const RingInputs& u, const LocalTable& l)
        : G(g), U(u), L(l), N(g.N), nCells(g.num_cells), nU((int)u.num_inputs) {
        if (u.N != g.N)  throw std::invalid_argument("RingAbstraction: grid and inputs differ in N");
        if (N > MAX_N)   throw std::invalid_argument("RingAbstraction: explicit tables limited to N <= 5");
        if (!l.built)    throw std::invalid_argument("RingAbstraction: local table not built");
    }

    // Fills LO / HI / VALID for every (cell, joint input).
    void build() {
        const size_t pairs = (size_t)nCells * nU;
        LO.assign(pairs * N, 0);
        HI.assign(pairs * N, 0);
        VALID.assign(pairs, 0);

        #pragma omp parallel for schedule(static)
        for (int64_t c = 0; c < nCells; ++c) {
            const std::vector<int> cells = G.decode(c + 1);   // 1-based cells of every room
            int digits[MAX_N];
            for (int k = 0; k < nU; ++k) {
                int v = k;                                     // per-room input indices
                for (int i = 0; i < N; ++i) { digits[i] = v % kNU; v /= kNU; }

                const size_t base = (size_t)c * nU + k;
                bool ok = true;
                for (int i = 0; i < N; ++i) {
                    const LocalEntry& e = localSuccessor(L, cells[(i - 1 + N) % N], cells[i],
                                                         cells[(i + 1) % N], digits[i]);
                    if (e.out) ok = false;
                    LO[base * N + i] = e.lo;
                    HI[base * N + i] = e.hi;
                }
                VALID[base] = ok;
            }
        }
    }

    // Successors of (1-based cell c, joint input k): either {HORS}, or every
    // cell of the box LO..HI (at most 2^N cells).
    void successeurs(int64_t c, int k, std::vector<int64_t>& out) const {
        out.clear();
        if (c <= 0 || c > nCells) { out.push_back(RingGrid::HORS); return; }
        const size_t base = (size_t)(c - 1) * nU + k;
        if (!VALID[base]) { out.push_back(RingGrid::HORS); return; }

        const int8_t* lo = &LO[base * N];
        const int8_t* hi = &HI[base * N];
        int cur[MAX_N];
        for (int i = 0; i < N; ++i) cur[i] = lo[i];

        while (true) {
            // encode the current box cell (room 1 fastest, 1-based)
            int64_t idx = 0, stride = 1;
            for (int i = 0; i < N; ++i) { idx += (int64_t)(cur[i] - 1) * stride; stride *= kND; }
            out.push_back(idx + 1);

            // odometer increment over the box
            int i = 0;
            while (i < N) {
                if (cur[i] < hi[i]) { ++cur[i]; break; }
                cur[i] = lo[i];
                ++i;
            }
            if (i == N) break;
        }
    }
};
