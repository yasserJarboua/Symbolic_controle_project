#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>

constexpr int     kND    = 10;
constexpr int     kNU    = 3;
constexpr int64_t kMICRO = 1000000;

struct RingParams {
    double alpha = 0.45;
    double beta  = 0.045;
    double gamma = 0.09;
    double Te    = -1.0;
    double Th    = 50.0;
    double Tmin  = 17.0;
    double Tmax  = 22.0;
    std::array<double, kNU> uValues = {0.0, 0.3, 0.6};

    int64_t cellsPerDegree = 0;
    int64_t A = 0;
    std::array<int64_t, kNU> C{};
    std::array<int64_t, kNU> K{};
    bool finalized = false;
};

inline int64_t toThousandths(double x, const char* name) {
    const double  s = x * 1000.0;
    const int64_t r = (int64_t)std::llround(s);
    if (std::fabs(s - (double)r) > 1e-9)
        throw std::invalid_argument(std::string(name) + " must be a multiple of 0.001");
    return r;
}

inline int64_t toInteger(double x, const char* name) {
    const int64_t r = (int64_t)std::llround(x);
    if (std::fabs(x - (double)r) > 1e-9)
        throw std::invalid_argument(std::string(name) + " must be an integer");
    return r;
}

inline void finalizeParams(RingParams& p) {
    const int64_t a    = toThousandths(p.alpha, "alpha");
    const int64_t b    = toThousandths(p.beta,  "beta");
    const int64_t g    = toThousandths(p.gamma, "gamma");
    const int64_t te   = toInteger(p.Te,   "Te");
    const int64_t th   = toInteger(p.Th,   "Th");
    const int64_t tmin = toInteger(p.Tmin, "Tmin");
    p.cellsPerDegree   = toInteger(kND / (p.Tmax - p.Tmin), "nd / (Tmax - Tmin)");

    p.A = a * 1000;
    for (int k = 0; k < kNU; ++k) {
        const int64_t um = toThousandths(p.uValues[k], "u");
        p.C[k] = kMICRO - 2 * a * 1000 - b * 1000 - g * um;
        const int64_t betaPlusGammaU = b * 1000 + g * um;
        p.K[k] = p.cellsPerDegree * (-tmin * betaPlusGammaU + b * 1000 * te + g * um * th);
    }
    p.finalized = true;
}

inline RingParams makeDefaultParams() {
    RingParams p;
    finalizeParams(p);
    return p;
}

inline bool isMonotone(const RingParams& p) {
    if (p.A < 0) return false;
    for (int k = 0; k < kNU; ++k)
        if (p.C[k] < 0) return false;
    return true;
}

inline int64_t roomNextCellUnits(const RingParams& p, int jl, int js, int jr, int k) {
    return p.C[k] * js + p.A * (int64_t)(jl + jr) + p.K[k];
}

inline int cellOfTemperature(const RingParams& p, double T) {
    if (T < p.Tmin || T > p.Tmax) return 0;
    const int d = (int)std::floor((T - p.Tmin) * (double)p.cellsPerDegree) + 1;
    return d > kND ? kND : d;
}
