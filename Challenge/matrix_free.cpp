// matrix_free.cpp — Monolithic safety fixed point with an implicit transition function.
//
// State index (0-based): s = Σ_i d_i · 10^i, with d_i = cell of room i+1 minus 1
// (room 1 fastest, same order as RingGrid::encode).

#include "matrix_free.hpp"
#include "metrics.hpp"
#include <bitset>
#include <stdexcept>
#ifdef _OPENMP
#  include <omp.h>
#endif

BitStateSet::BitStateSet(int64_t n_, bool value) : n(n_), nWords((n_ + 63) / 64) {
    words.reset(new std::atomic<uint64_t>[nWords]);
    for (int64_t w = 0; w < nWords; ++w) words[w].store(value ? ~0ull : 0ull);
    // clear the unused bits of the last word
    if (value && (n & 63)) words[nWords - 1].store((1ull << (n & 63)) - 1);
}

int64_t BitStateSet::count() const {
    int64_t c = 0;
    for (int64_t w = 0; w < nWords; ++w)
        c += (int64_t)std::bitset<64>(words[w].load()).count();
    return c;
}

namespace {

// Fast path: ξ ∈ Pre(Q_s) ⇔ every cyclic triple has a non-OUT input.
inline bool fastCheck(const int* d, int N, const bool (&ok)[kND][kND][kND]) {
    for (int i = 0; i < N; ++i)
        if (!ok[d[(i - 1 + N) % N]][d[i]][d[(i + 1) % N]]) return false;
    return true;
}

// General path: ∃σ such that every cell of the successor box is in R.
bool generalCheck(const int* d, int N, const LocalTable& L, const BitStateSet& R) {
    int nCand[kMatrixFreeMaxN];                          // number of candidate inputs per room
    const LocalEntry* entry[kMatrixFreeMaxN][kNU];       // their local successors

    // Per-room pruning: only inputs whose local successor stays in [17, 22].
    for (int i = 0; i < N; ++i) {
        nCand[i] = 0;
        for (int k = 0; k < kNU; ++k) {
            const LocalEntry& e = L.delta[d[(i - 1 + N) % N]][d[i]][d[(i + 1) % N]][k];
            if (!e.out) { entry[i][nCand[i]] = &e; nCand[i]++; }
        }
        if (nCand[i] == 0) return false;
    }

    // Enumerate the remaining joint inputs (odometer over candidate indices).
    int pick[kMatrixFreeMaxN] = {0};
    while (true) {
        // Enumerate the successor box of this joint input.
        int lo[kMatrixFreeMaxN], hi[kMatrixFreeMaxN], cur[kMatrixFreeMaxN];
        for (int i = 0; i < N; ++i) {
            lo[i] = entry[i][pick[i]]->lo - 1;   // 0-based cells
            hi[i] = entry[i][pick[i]]->hi - 1;
            cur[i] = lo[i];
        }
        bool inside = true;
        while (inside) {
            int64_t s = 0, stride = 1;
            for (int i = 0; i < N; ++i) { s += cur[i] * stride; stride *= kND; }
            if (!R.test(s)) { inside = false; break; }
            int i = 0;
            while (i < N) {
                if (cur[i] < hi[i]) { ++cur[i]; break; }
                cur[i] = lo[i];
                ++i;
            }
            if (i == N) break;
        }
        if (inside) return true;                 // this σ keeps g(ξ,σ) ⊆ R

        int i = 0;                               // next joint input
        while (i < N) {
            if (++pick[i] < nCand[i]) break;
            pick[i] = 0;
            ++i;
        }
        if (i == N) return false;                // no input works
    }
}

}  // namespace

MatrixFreeResult synthesizeSafetyMatrixFree(const LocalTable& L, int N, int threads) {
    if (!L.built) throw std::invalid_argument("matrix-free: local table not built");
    if (N < 3 || N > kMatrixFreeMaxN)
        throw std::invalid_argument("matrix-free: N must be in 3..11");
#ifdef _OPENMP
    if (threads > 0) omp_set_num_threads(threads);
#else
    (void)threads;
#endif

    MatrixFreeResult res;
    res.N = N;
    res.total = 1;
    for (int i = 0; i < N; ++i) res.total *= kND;

    // ok[a][b][c] (0-based): the triple has at least one input that is not OUT.
    bool ok[kND][kND][kND];
    for (int a = 0; a < kND; ++a)
        for (int b = 0; b < kND; ++b)
            for (int c = 0; c < kND; ++c) {
                ok[a][b][c] = false;
                for (int k = 0; k < kNU; ++k)
                    if (!L.delta[a][b][c][k].out) ok[a][b][c] = true;
            }

    Timer timer;
    BitStateSet R(res.total, true);              // R_0 = Q_s
    res.bitsetMB = R.megabytes();
    int64_t size = res.total;

    while (true) {
        const bool full = (size == res.total);   // R_k = Q_s → fast path is exact
        if (!full) res.fastPathOnly = false;
        int64_t removed = 0;

        #pragma omp parallel for schedule(dynamic, 1024) reduction(+ : removed)
        for (int64_t w = 0; w < R.nWords; ++w) {
            const uint64_t word = R.words[w].load(std::memory_order_relaxed);
            if (!word) continue;

            // digits of the first state of this word
            int d[kMatrixFreeMaxN];
            int64_t v = w * 64;
            for (int i = 0; i < N; ++i) { d[i] = (int)(v % kND); v /= kND; }

            uint64_t clearMask = 0;
            for (int b = 0; b < 64 && w * 64 + b < res.total; ++b) {
                if ((word >> b) & 1u) {
                    const bool keep = full ? fastCheck(d, N, ok) : generalCheck(d, N, L, R);
                    if (!keep) clearMask |= (1ull << b);
                }
                // next state (odometer, room 1 fastest)
                int i = 0;
                while (i < N) { if (++d[i] < kND) break; d[i] = 0; ++i; }
            }
            if (clearMask) {
                R.words[w].fetch_and(~clearMask, std::memory_order_relaxed);
                removed += (int64_t)std::bitset<64>(clearMask).count();
            }
        }

        res.passes++;
        size -= removed;
        if (removed == 0) break;                 // R_{k+1} = R_k: fixed point
    }

    res.controllable = size;
    res.seconds = timer.seconds();
    return res;
}
