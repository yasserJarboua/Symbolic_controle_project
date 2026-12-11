
#include "safety_controller.hpp"
#include "metrics.hpp"
#include <fstream>
#include <stdexcept>

void synthesizeSafetyInto(const LocalTable& L, SafetyResult& R) {
    if (!L.built)
        throw std::invalid_argument("synthesizeSafety: local table not built");

    Timer timer;
    R.blockedTriples.clear();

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

    R.full = R.blockedTriples.empty();
    R.iterations = 1;
    R.synthSeconds = timer.seconds();
}

SafetyResult synthesizeSafety(const LocalTable& L) {
    SafetyResult R;
    synthesizeSafetyInto(L, R);
    return R;
}

namespace {
constexpr int P = kND * kND;
using Mat = std::vector<long double>;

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
}

long double controllableFraction(const SafetyResult& R, uint64_t N) {
    if (N < 3) throw std::invalid_argument("controllableFraction: N must be >= 3");

    Mat M(P * P, 0.0L);
    for (int a = 0; a < kND; ++a)
        for (int b = 0; b < kND; ++b)
            for (int c = 0; c < kND; ++c)
                if (R.mask[a][b][c] != 0)
                    M[(a * kND + b) * P + (b * kND + c)] = 1.0L / kND;

    Mat result(P * P, 0.0L);
    for (int i = 0; i < P; ++i) result[i * P + i] = 1.0L;
    Mat base = M;
    for (uint64_t e = N; e > 0; e >>= 1) {
        if (e & 1) result = multiply(result, base);
        if (e > 1) base = multiply(base, base);
    }

    long double trace = 0.0L;
    for (int i = 0; i < P; ++i) trace += result[i * P + i];
    return trace;
}

bool exportController(const SafetyResult& R, const RingParams& p, const std::string& file) {
    std::ofstream f(file);
    if (!f) return false;
    f << "# Safety controller: room i may use any listed heater level\n"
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
