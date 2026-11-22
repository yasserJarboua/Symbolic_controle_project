#pragma once
// ring_grid.hpp — State grids and input sets of the ring (same role as Task/abstraction.hpp).
//
// CONVENTIONS (identical to the Task project and to the article)
//   cell 0 = HORS ("hors de X", outside the safe set, sink state)
//   cells 1..kND = valid cells of one room, cell j = [Tmin + (j−1)·w, Tmin + j·w], w = 0.5
//   global state: 1-based flat index, room 1 varies fastest
//       idx = 1 + Σ_i (cell_i − 1) · kND^(i−1)
//   joint input: val = Σ_i k_i · kNU^(i−1), room 1 varies fastest
//
// RoomGrid / RoomInputs describe ONE room and are all the factored method needs.
// RingGrid / RingInputs describe the monolithic model (10^N states, 3^N inputs)
// and are only used by the explicit and matrix-free engines.

#include <array>
#include <cstdint>
#include <stdexcept>
#include <vector>
#include "ring_model.hpp"

// ──────────────────────────────────────────────────────────────
//  RoomGrid — uniform partition of [Tmin, Tmax] into kND cells
// ──────────────────────────────────────────────────────────────
struct RoomGrid {
    double lo;                  // Tmin = 17
    double hi;                  // Tmax = 22
    int    n = kND;             // number of cells (10)
    double cell_size;           // 0.5 °C
    static constexpr int HORS = 0;

    explicit RoomGrid(const RingParams& p)
        : lo(p.Tmin), hi(p.Tmax), cell_size((p.Tmax - p.Tmin) / kND) {}
};

// ──────────────────────────────────────────────────────────────
//  RingGrid — the N-room state grid {1..kND}^N ∪ {HORS}
// ──────────────────────────────────────────────────────────────
struct RingGrid {
    int      N;                 // number of rooms
    RoomGrid room;              // grid of a single room
    int64_t  num_cells;         // kND^N
    int64_t  total_states;      // num_cells + 1 (with HORS)
    static constexpr int64_t HORS = 0;
    static constexpr int     MAX_N = 18;   // 10^18 < 2^63

    RingGrid(int N_, const RingParams& p) : N(N_), room(p) {
        if (N < 3)     throw std::invalid_argument("the ring needs N >= 3 rooms");
        if (N > MAX_N) throw std::invalid_argument("10^N does not fit in 64 bits for N > 18");
        num_cells = 1;
        for (int i = 0; i < N; ++i) num_cells *= kND;
        total_states = num_cells + 1;
    }

    // (cell_1, …, cell_N), each in 1..kND  →  1-based flat index
    int64_t encode(const std::vector<int>& cells) const {
        int64_t idx = 0, stride = 1;
        for (int i = 0; i < N; ++i) {
            idx += (int64_t)(cells[i] - 1) * stride;
            stride *= kND;
        }
        return idx + 1;
    }

    // 1-based flat index  →  (cell_1, …, cell_N)
    std::vector<int> decode(int64_t idx) const {
        std::vector<int> cells(N);
        int64_t f = idx - 1;
        for (int i = 0; i < N; ++i) {
            cells[i] = (int)(f % kND) + 1;
            f /= kND;
        }
        return cells;
    }
};

// ──────────────────────────────────────────────────────────────
//  RoomInputs — the kNU heater levels of one room
// ──────────────────────────────────────────────────────────────
struct RoomInputs {
    std::array<double, kNU> values;   // {0, 0.3, 0.6}
    int m = kNU;

    explicit RoomInputs(const RingParams& p) : values(p.uValues) {}
};

// ──────────────────────────────────────────────────────────────
//  RingInputs — joint inputs {0..kNU−1}^N of the monolithic model
// ──────────────────────────────────────────────────────────────
struct RingInputs {
    int        N;
    int64_t    num_inputs;      // kNU^N
    RoomInputs room;

    RingInputs(int N_, const RingParams& p) : N(N_), room(p) {
        if (N > 30) throw std::invalid_argument("3^N joint inputs: N too large");
        num_inputs = 1;
        for (int i = 0; i < N; ++i) num_inputs *= kNU;
    }

    // Joint input index → per-room input indices (room 1 fastest).
    std::vector<int> decode(int64_t val) const {
        std::vector<int> k(N);
        for (int i = 0; i < N; ++i) {
            k[i] = (int)(val % kNU);
            val /= kNU;
        }
        return k;
    }
};
