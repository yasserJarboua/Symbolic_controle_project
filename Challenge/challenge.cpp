// Circular-building safety synthesis, C++ port of the Python engines.
//
//   challenge factored [--export FILE]
//       Factored abstraction (one 3000-entry local table, valid for every N)
//       and one-iteration fixed point.  See README.md for the proof.
//
//   challenge explicit N [--threads T] [--store] [--w0 FILE] [--dump FILE]
//       Monolithic baseline over all 10^N symbolic states, multithreaded.
//       Default is matrix-free: successor boxes are recomputed on demand and
//       the only large array is the 10^N-bit safe set.  With --store the
//       transition tables are materialised first (3*N bytes per state) so
//       that T_abs and T_ctrl are separately measurable.
//       --w0 restricts the safe set to a subset of the grid (raw bitmap,
//       bit s of the file = state s); --dump writes the resulting set.
//
// All transitions are decided in exact integer arithmetic (cell units * 1000).
// State index: s = sum_i q_i * 10^(N-1-i).
//
// Build: g++ -O3 -march=native -std=c++17 -pthread challenge.cpp -o challenge

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
static double peakMemoryMB() {
    PROCESS_MEMORY_COUNTERS pmc;
    K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    return pmc.PeakWorkingSetSize / 1048576.0;
}
#else
#include <sys/resource.h>
static double peakMemoryMB() {
    rusage r;
    getrusage(RUSAGE_SELF, &r);
#ifdef __APPLE__
    return r.ru_maxrss / 1048576.0;
#else
    return r.ru_maxrss / 1024.0;
#endif
}
#endif

// ---------------------------------------------------------------- model ----
// T_i+ = c(u) T_i + alpha (T_{i-1} + T_{i+1}) + k(u), in cell units j = (T - 17) / 0.5:
//   z = c(u) j_i + alpha (j_{i-1} + j_{i+1}) + kappa(u),  everything scaled by D = 1000.
static const int ND = 10;            // cells per room
static const int NU = 3;             // input values per room
static const int U10[NU] = {0, 3, 6};  // u in tenths
static const int D = 1000;
static const int A = 450;            // alpha * D
static int C[NU], K[NU];
static const uint8_t UNSAFE = 0xFF;
static const int MAXN = 18;          // 10^18 < 2^63

static void initModel() {
    for (int u = 0; u < NU; ++u) {
        // c(u) * 1000 = 1000 - 2*450 - 45 - 90*u            -> 55, 28, 1  (>= 0: monotone)
        C[u] = 1000 - 2 * A - 45 - 9 * U10[u];
        // kappa(u) * 1000 = (-(beta + gamma u) * 17 + beta * Te + gamma * Th * u) / 0.5 * 1000
        K[u] = 2 * (-(45 + 9 * U10[u]) * 17 + 45 * (-1) + 9 * U10[u] * 50);
    }
}

// Successor cell range of a room in cell d whose neighbours' cells sum to nb.
// Encoding: UNSAFE, or lo | (hi - lo) << 4.  Cells are closed intervals, so a
// bound on a cell boundary reaches both adjacent cells.
static inline uint8_t successor(int u, int d, int nb) {
    int zlo = C[u] * d + A * nb + K[u];
    int zhi = zlo + C[u] + 2 * A;                  // upper corner: every j + 1
    if (zlo < 0 || zhi > ND * D) return UNSAFE;
    int lo = zlo == 0 ? 0 : (zlo - 1) / D;         // ceil(zlo / D) - 1, clipped at 0
    int hi = std::min(ND - 1, zhi / D);            // floor(zhi / D), clipped
    return (uint8_t)(lo | ((hi - lo) << 4));       // hi - lo <= 1 since c + 2 alpha < 1
}

using Clock = std::chrono::steady_clock;
static double seconds(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double>(b - a).count();
}

// ------------------------------------------------------------- factored ----
static int runFactored(const char* exportFile) {
    const int reps = 2001;
    std::vector<double> tAbs(reps), tCtrl(reps);
    static uint8_t table[NU][ND][ND][ND];          // [u][left][self][right]
    static uint8_t mask[ND][ND][ND];
    int blocked = 0;
    for (int r = 0; r < reps; ++r) {
        auto t0 = Clock::now();
        for (int u = 0; u < NU; ++u)
            for (int a = 0; a < ND; ++a)
                for (int b = 0; b < ND; ++b)
                    for (int c = 0; c < ND; ++c)
                        table[u][a][b][c] = successor(u, b, a + c);
        auto t1 = Clock::now();
        // Fixed point, iteration 1 from W0 = Q: a state survives iff every
        // neighbour triple has a safe input.  No blocked triple => W1 = Q = W0.
        blocked = 0;
        for (int a = 0; a < ND; ++a)
            for (int b = 0; b < ND; ++b)
                for (int c = 0; c < ND; ++c) {
                    uint8_t m = 0;
                    for (int u = 0; u < NU; ++u)
                        if (table[u][a][b][c] != UNSAFE) m |= (uint8_t)(1 << u);
                    mask[a][b][c] = m;
                    blocked += (m == 0);
                }
        auto t2 = Clock::now();
        tAbs[r] = seconds(t0, t1);
        tCtrl[r] = seconds(t1, t2);
    }
    std::sort(tAbs.begin(), tAbs.end());
    std::sort(tCtrl.begin(), tCtrl.end());
    if (exportFile) {
        FILE* f = fopen(exportFile, "wb");
        if (!f) { perror(exportFile); return 1; }
        fwrite(mask, 1, sizeof(mask), f);
        fclose(f);
    }
    bool full = blocked == 0;
    printf("{\"engine\":\"factored-cpp\",\"t_abs\":%.3e,\"t_ctrl\":%.3e,\"iterations\":1,"
           "\"blocked_triples\":%d,\"full\":%s,\"controllable_pct\":%s,\"peak_mb\":%.1f}\n",
           tAbs[reps / 2], tCtrl[reps / 2], blocked, full ? "true" : "false",
           full ? "100.0" : "null", peakMemoryMB());
    return full ? 0 : 2;
}

// ------------------------------------------------------------- explicit ----
struct Explicit {
    int N = 0;
    uint64_t S = 0, words = 0;
    uint64_t pw[MAXN];
    std::unique_ptr<std::atomic<uint64_t>[]> W;    // safe set, one bit per state
    std::vector<uint8_t> table;                     // --store: [state][room][u]
    bool stored = false;
    int threads = 1;

    bool test(uint64_t s) const {
        return (W[s >> 6].load(std::memory_order_relaxed) >> (s & 63)) & 1;
    }

    // Is there a joint input whose successor box lies inside W?  row = 3 bytes per room.
    bool existsSafeInput(const uint8_t* row, int i, uint64_t base, int nExt, uint64_t* ext) const {
        if (i == N) {
            for (uint64_t m = 0; m < (1ull << nExt); ++m) {   // every cell of the box
                uint64_t idx = base;
                for (int b = 0; b < nExt; ++b)
                    if ((m >> b) & 1) idx += ext[b];
                if (!test(idx)) return false;
            }
            return true;
        }
        for (int u = 0; u < NU; ++u) {
            uint8_t e = row[3 * i + u];
            if (e == UNSAFE) continue;
            ext[nExt] = pw[i];
            if (existsSafeInput(row, i + 1, base + (uint64_t)(e & 15) * pw[i],
                                nExt + (e >> 4), ext))
                return true;
        }
        return false;
    }

    // One sweep over [s0, s1).  build = fill the stored table; otherwise apply
    // the safety operator in place (chaotic iteration: any order of removals
    // converges to the same greatest fixed point).  Returns states removed.
    uint64_t sweep(uint64_t s0, uint64_t s1, bool build, bool wIsFullGrid) {
        int d[MAXN];
        uint8_t local[3 * MAXN];
        uint64_t ext[MAXN];
        uint64_t removed = 0;
        uint8_t blockedRoom[MAXN] = {0};   // room has no in-range input
        int blockedCount = 0;
        auto recompute = [&](int i) {
            int nb = d[i == 0 ? N - 1 : i - 1] + d[i == N - 1 ? 0 : i + 1];
            uint8_t all = UNSAFE;
            for (int u = 0; u < NU; ++u) all &= (local[3 * i + u] = successor(u, d[i], nb));
            uint8_t b = (all == UNSAFE);
            blockedCount += (int)b - (int)blockedRoom[i];
            blockedRoom[i] = b;
        };
        const bool needLocal = build || !stored;
        for (uint64_t s = s0; s < s1; ++s) {
            if (needLocal) {
                if (s == s0) {
                    uint64_t r = s;
                    for (int i = N - 1; i >= 0; --i) { d[i] = (int)(r % ND); r /= ND; }
                    for (int i = 0; i < N; ++i) recompute(i);
                } else {
                    // Odometer step: digits k..N-1 change, so only rooms
                    // k-1..N-1 and room 0 (neighbour of N-1) need recomputing.
                    int k = N - 1;
                    while (d[k] == ND - 1) d[k--] = 0;
                    ++d[k];
                    for (int i = std::max(k - 1, 1); i < N; ++i) recompute(i);
                    recompute(0);
                }
            }
            if (build) {
                memcpy(&table[s * 3 * N], local, 3 * N);
                continue;
            }
            uint64_t bit = 1ull << (s & 63);
            if (!(W[s >> 6].load(std::memory_order_relaxed) & bit)) continue;
            const uint8_t* row = stored ? &table[s * 3 * N] : local;
            bool ok = true;
            if (stored) {
                for (int i = 0; i < N && ok; ++i)
                    ok = (row[3 * i] & row[3 * i + 1] & row[3 * i + 2]) != UNSAFE;
            } else {
                ok = blockedCount == 0;
            }
            // Post inside the full grid <=> every room has an in-range input.
            if (ok && !wIsFullGrid) ok = existsSafeInput(row, 0, 0, 0, ext);
            if (!ok) {
                W[s >> 6].fetch_and(~bit, std::memory_order_relaxed);
                ++removed;
            }
        }
        return removed;
    }

    uint64_t parallelSweep(bool build, bool wIsFullGrid) {
        const uint64_t chunk = 1ull << 18;            // multiple of 64
        std::atomic<uint64_t> next{0}, removed{0};
        auto work = [&] {
            uint64_t local = 0;
            for (;;) {
                uint64_t s0 = next.fetch_add(chunk);
                if (s0 >= S) break;
                local += sweep(s0, std::min(S, s0 + chunk), build, wIsFullGrid);
            }
            removed += local;
        };
        std::vector<std::thread> pool;
        for (int t = 1; t < threads; ++t) pool.emplace_back(work);
        work();
        for (auto& t : pool) t.join();
        return removed.load();
    }
};

static int runExplicit(int N, int threads, bool store, const char* w0File, const char* dumpFile) {
    if (N < 3 || N > MAXN) { fprintf(stderr, "N must be in 3..%d\n", MAXN); return 1; }
    Explicit e;
    e.N = N;
    e.threads = threads;
    e.stored = store;
    e.S = 1;
    for (int i = 0; i < N; ++i) e.S *= ND;
    e.pw[N - 1] = 1;
    for (int i = N - 2; i >= 0; --i) e.pw[i] = e.pw[i + 1] * ND;
    e.words = (e.S + 63) / 64;

    double tAbs = 0;
    if (store) {
        auto t0 = Clock::now();
        e.table.resize(e.S * 3 * N);
        e.parallelSweep(true, false);
        tAbs = seconds(t0, Clock::now());
    }

    auto t0 = Clock::now();
    e.W.reset(new std::atomic<uint64_t>[e.words]);
    bool fullGrid = true;
    if (w0File) {
        std::vector<uint8_t> buf(e.words * 8, 0);
        FILE* f = fopen(w0File, "rb");
        if (!f) { perror(w0File); return 1; }
        size_t got = fread(buf.data(), 1, (e.S + 7) / 8, f);
        fclose(f);
        if (got != (e.S + 7) / 8) { fprintf(stderr, "%s: wrong size\n", w0File); return 1; }
        for (uint64_t w = 0; w < e.words; ++w) {
            uint64_t v = 0;
            for (int b = 7; b >= 0; --b) v = (v << 8) | buf[w * 8 + b];
            e.W[w].store(v, std::memory_order_relaxed);
        }
        fullGrid = false;
    } else {
        for (uint64_t w = 0; w < e.words; ++w) e.W[w].store(~0ull, std::memory_order_relaxed);
    }
    if (e.S & 63) {
        uint64_t keep = (1ull << (e.S & 63)) - 1;
        e.W[e.words - 1].store(e.W[e.words - 1].load() & keep);
    }

    int passes = 0;
    for (;;) {
        ++passes;
        uint64_t removed = e.parallelSweep(false, fullGrid);
        if (removed == 0) break;      // a sweep with no removal: fixed point
        fullGrid = false;
    }
    double tCtrl = seconds(t0, Clock::now());

    uint64_t count = 0;
    for (uint64_t w = 0; w < e.words; ++w) count += (uint64_t)__builtin_popcountll(e.W[w].load());

    if (dumpFile) {
        FILE* f = fopen(dumpFile, "wb");
        if (!f) { perror(dumpFile); return 1; }
        for (uint64_t w = 0; w < e.words; ++w) {
            uint64_t v = e.W[w].load();
            uint8_t bytes[8];
            for (int b = 0; b < 8; ++b) bytes[b] = (uint8_t)(v >> (8 * b));
            uint64_t n = std::min<uint64_t>(8, (e.S + 7) / 8 - w * 8);
            fwrite(bytes, 1, n, f);
        }
        fclose(f);
    }

    printf("{\"engine\":\"explicit-cpp\",\"N\":%d,\"threads\":%d,\"stored\":%s,"
           "\"t_abs\":%.6f,\"t_ctrl\":%.6f,\"passes\":%d,\"controllable_states\":%llu,"
           "\"states\":%llu,\"controllable_pct\":%.6f,\"peak_mb\":%.1f}\n",
           N, threads, store ? "true" : "false", tAbs, tCtrl, passes,
           (unsigned long long)count, (unsigned long long)e.S,
           100.0 * (double)count / (double)e.S, peakMemoryMB());
    return 0;
}

int main(int argc, char** argv) {
    initModel();
    if (argc >= 2 && !strcmp(argv[1], "factored")) {
        const char* exp = nullptr;
        for (int i = 2; i + 1 < argc; ++i)
            if (!strcmp(argv[i], "--export")) exp = argv[i + 1];
        return runFactored(exp);
    }
    if (argc >= 3 && !strcmp(argv[1], "explicit")) {
        int threads = (int)std::max(1u, std::thread::hardware_concurrency());
        bool store = false;
        const char *w0 = nullptr, *dump = nullptr;
        for (int i = 3; i < argc; ++i) {
            if (!strcmp(argv[i], "--store")) store = true;
            else if (!strcmp(argv[i], "--threads") && i + 1 < argc) threads = atoi(argv[++i]);
            else if (!strcmp(argv[i], "--w0") && i + 1 < argc) w0 = argv[++i];
            else if (!strcmp(argv[i], "--dump") && i + 1 < argc) dump = argv[++i];
            else { fprintf(stderr, "unknown option %s\n", argv[i]); return 1; }
        }
        return runExplicit(atoi(argv[2]), std::max(1, threads), store, w0, dump);
    }
    fprintf(stderr,
            "usage: %s factored [--export FILE]\n"
            "       %s explicit N [--threads T] [--store] [--w0 FILE] [--dump FILE]\n",
            argv[0], argv[0]);
    return 1;
}
