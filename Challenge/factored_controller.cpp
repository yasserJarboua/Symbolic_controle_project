// factored_controller.cpp — Factored safety synthesis, counting and controller export.

#include "factored_controller.hpp"
#include "metrics.hpp"
#include <fstream>
#include <stdexcept>

void synthesizeFactoredSafetyInto(const LocalTable& L, FactoredSafetyResult& R) {
    if (!L.built)
        throw std::invalid_argument("synthesizeFactoredSafety: local table not built");

    Timer timer;
    R.blockedTriples.clear();

    // Iteration 1 of Algorithm 1 from R_0 = Q_s (a product set):
    // for each triple keep the inputs whose local successor stays inside [17, 22].
    for (int a = 1; a <= kND; ++a)
    for (int b = 1; b <= kND; ++b)
    for (int c = 1; c <= kND; ++c) {
        uint8_t m = 0;
        for (int k = 0; k < kNU; ++k)
            if (!localSuccessor(L, a, b, c, k).out)
                m |= (uint8_t)(1u << k);
        R.mask[a - 1][b - 1][c - 1] = m;
        if (m == 0) R.blockedTriples.push_back({a, b, c});
    }

    // No blocked triple ⇒ Pre(R_0) = R_0 ⇒ fixed point after one iteration.
    R.full = R.blockedTriples.empty();
    R.iterations = 1;
    R.synthSeconds = timer.seconds();
}

FactoredSafetyResult synthesizeFactoredSafety(const LocalTable& L) {
    FactoredSafetyResult R;
    synthesizeFactoredSafetyInto(L, R);
    return R;
}

// ── transfer-matrix counting ─────────────────────────────────────────────
namespace {
constexpr int P = kND * kND;                       // number of cell pairs (a, b)
using Mat = std::vector<long double>;              // P × P, row-major

Mat multiply(const Mat& X, const Mat& Y) {
    Mat Z(P * P, 0.0L);
    for (int i = 0; i < P; ++i)
        for (int k = 0; k < P; ++k) {
            const long double x = X[i * P + k];
            if (x == 0.0L) continue;
            for (int j = 0; j < P; ++j) Z[i * P + j] += x * Y[k * P + j];
        }
    return Z;
}
}  // namespace

long double controllableFraction(const FactoredSafetyResult& R, int N) {
    if (N < 3) throw std::invalid_argument("controllableFraction: N must be >= 3");

    // M[(a,b),(b,c)] = 1/kND if mask(a,b,c) ≠ ∅.  Dividing by kND at every step
    // makes trace(M^N) the FRACTION |R_1| / kND^N directly, without overflow.
    Mat M(P * P, 0.0L);
    for (int a = 0; a < kND; ++a)
        for (int b = 0; b < kND; ++b)
            for (int c = 0; c < kND; ++c)
                if (R.mask[a][b][c] != 0)
                    M[(a * kND + b) * P + (b * kND + c)] = 1.0L / kND;

    // Fast exponentiation: O(P^3 log N).
    Mat result(P * P, 0.0L);
    for (int i = 0; i < P; ++i) result[i * P + i] = 1.0L;
    Mat base = M;
    for (long long e = N; e > 0; e >>= 1) {
        if (e & 1) result = multiply(result, base);
        if (e > 1) base = multiply(base, base);
    }

    long double trace = 0.0L;
    for (int i = 0; i < P; ++i) trace += result[i * P + i];
    return trace;
}

// ── controller export ────────────────────────────────────────────────────
bool exportController(const FactoredSafetyResult& R, const RingParams& p, const std::string& file) {
    std::ofstream f(file);
    if (!f) return false;
    f << "# Factored safety controller: room i may use any listed heater level\n"
      << "# when (left, self, right) cells = (a, b, c). Cell j = ["
      << p.Tmin << " + 0.5(j-1), " << p.Tmin << " + 0.5j].\n";
    for (int a = 1; a <= kND; ++a)
    for (int b = 1; b <= kND; ++b)
    for (int c = 1; c <= kND; ++c) {
        f << a << ' ' << b << ' ' << c << " :";
        const uint8_t m = localMask(R, a, b, c);
        for (int k = 0; k < kNU; ++k)
            if (m & (1u << k)) f << ' ' << p.uValues[k];
        f << '\n';
    }
    return true;
}
