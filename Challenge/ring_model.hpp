#pragma once
// ring_model.hpp — Model of the N-room circular building (project slides 14–16).
//
//   T_i(t+1) = T_i + α (T_{i+1} + T_{i-1} − 2 T_i) + β (Te − T_i) + γ (Th − T_i) u_i
//
// with circular indexing (room 0 = room N, room N+1 = room 1) and
//   Te = −1, Th = 50, α = 0.45, β = 0.045, γ = 0.09,
//   X = [17, 22]^N,  u_i ∈ {0, 0.3, 0.6}  (nu = 3),  nd = 10 cells per room.
//
// Grouping the terms, one room is an affine map of (left, self, right):
//
//   T_i+ = c(u) T_i + α (T_{i−1} + T_{i+1}) + k(u)
//   c(u) = 1 − 2α − β − γu      (= 0.055, 0.028, 0.001 for u = 0, 0.3, 0.6)
//   k(u) = β Te + γ Th u
//
// All coefficients are ≥ 0, so the system is MONOTONE (cooperative): the image
// of a box is bounded by the images of its lowest and highest corners
// (article §1.1.3). This is what makes the abstraction exact and cheap.
//
// EXACT ARITHMETIC
// Some cell corners land exactly on a cell boundary (e.g. T_i = 19 with
// neighbours summing to 40 and u = 0 gives exactly 19.0). In double precision
// 0.055 is not representable, so such a point could fall on the wrong side.
// The abstraction therefore works in integer "micro cell units":
//
//   j = (T − Tmin) · cellsPerDegree        (cell coordinate, cell d = [d−1, d[,
//                                            last cell kND = [kND−1, kND] closed)
//   j+ = c(u) j_i + α (j_{i−1} + j_{i+1}) + κ(u)
//   κ(u) = cellsPerDegree · (−Tmin (β + γu) + β Te + γ Th u)
//
// with every coefficient multiplied by kMICRO = 10^6, which is exact as long as
// α, β, γ and the inputs are multiples of 0.001, and Te, Th, Tmin are integers.

#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>

constexpr int     kND    = 10;        // cells per room (fixed by the competition)
constexpr int     kNU    = 3;         // input values per room (fixed by the competition)
constexpr int64_t kMICRO = 1000000;   // integer scaling of all coefficients

// ──────────────────────────────────────────────────────────────
//  RingParams — physical constants + their exact integer form
// ──────────────────────────────────────────────────────────────
struct RingParams {
    // Physical parameters (slide 14)
    double alpha = 0.45;    // coupling between neighbouring rooms
    double beta  = 0.045;   // loss to the outside
    double gamma = 0.09;    // heater gain
    double Te    = -1.0;    // outside temperature
    double Th    = 50.0;    // heater temperature
    double Tmin  = 17.0;    // safe set S = [Tmin, Tmax]^N  (slide 15)
    double Tmax  = 22.0;
    std::array<double, kNU> uValues = {0.0, 0.3, 0.6};   // quantised heater levels

    // Exact integer form, filled by finalizeParams()
    int64_t cellsPerDegree = 0;          // kND / (Tmax − Tmin) = 2
    int64_t A = 0;                       // α · kMICRO
    std::array<int64_t, kNU> C{};        // c(u_k) · kMICRO
    std::array<int64_t, kNU> K{};        // κ(u_k) · kMICRO
    bool finalized = false;
};

// Converts x to thousandths and checks the conversion is exact.
inline int64_t toThousandths(double x, const char* name) {
    const double  s = x * 1000.0;
    const int64_t r = (int64_t)std::llround(s);
    if (std::fabs(s - (double)r) > 1e-9)
        throw std::invalid_argument(std::string(name) + " must be a multiple of 0.001");
    return r;
}

// Converts x to an integer and checks the conversion is exact.
inline int64_t toInteger(double x, const char* name) {
    const int64_t r = (int64_t)std::llround(x);
    if (std::fabs(x - (double)r) > 1e-9)
        throw std::invalid_argument(std::string(name) + " must be an integer");
    return r;
}

// Computes the exact integer coefficients A, C[k], K[k] from the physical ones.
inline void finalizeParams(RingParams& p) {
    const int64_t a    = toThousandths(p.alpha, "alpha");
    const int64_t b    = toThousandths(p.beta,  "beta");
    const int64_t g    = toThousandths(p.gamma, "gamma");
    const int64_t te   = toInteger(p.Te,   "Te");
    const int64_t th   = toInteger(p.Th,   "Th");
    const int64_t tmin = toInteger(p.Tmin, "Tmin");
    p.cellsPerDegree   = toInteger(kND / (p.Tmax - p.Tmin), "nd / (Tmax - Tmin)");

    p.A = a * 1000;                                       // α  in micro units
    for (int k = 0; k < kNU; ++k) {
        const int64_t um = toThousandths(p.uValues[k], "u");
        // c(u) = 1 − 2α − β − γu                          (thousandths·thousandths = micro)
        p.C[k] = kMICRO - 2 * a * 1000 - b * 1000 - g * um;
        // κ(u) = cpd · (−Tmin (β + γu) + β Te + γ Th u)
        const int64_t betaPlusGammaU = b * 1000 + g * um;
        p.K[k] = p.cellsPerDegree * (-tmin * betaPlusGammaU + b * 1000 * te + g * um * th);
    }
    p.finalized = true;
}

// The competition instance, ready to use.
inline RingParams makeDefaultParams() {
    RingParams p;
    finalizeParams(p);
    return p;
}

// True if every coefficient of the affine map is ≥ 0 (cooperative system).
// At u = 0.6 the self-coefficient is only 0.001: a heater level above 0.611
// would break monotonicity and the corner method would no longer be valid.
inline bool isMonotone(const RingParams& p) {
    if (p.A < 0) return false;
    for (int k = 0; k < kNU; ++k)
        if (p.C[k] < 0) return false;
    return true;
}

// Next cell coordinate of one room, exact, in micro cell units.
//   jl, js, jr : integer cell coordinates (0..kND) of left, self, right
//   k          : input index (0..kNU−1)
// Used on cell corners only, which is all the abstraction needs.
inline int64_t roomNextCellUnits(const RingParams& p, int jl, int js, int jr, int k) {
    return p.C[k] * js + p.A * (int64_t)(jl + jr) + p.K[k];
}

// Quantizer: the cell (1..kND) that contains temperature T, or 0 (HORS) if T is
// outside [Tmin, Tmax]. Cells are disjoint: cell d = [Tmin + (d−1)/cpd, Tmin + d/cpd[,
// and the last cell is closed so that T = Tmax belongs to cell kND.
// This is how a real heater would read its sensors before applying the controller.
inline int cellOfTemperature(const RingParams& p, double T) {
    if (T < p.Tmin || T > p.Tmax) return 0;
    const int d = (int)std::floor((T - p.Tmin) * (double)p.cellsPerDegree) + 1;
    return d > kND ? kND : d;
}
