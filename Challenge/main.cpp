// main.cpp — Command line for the circular-building challenge (slides 14–16).
//
//   challenge factored [N ...]               factored engine, any N (default list below)
//   challenge explicit N                     explicit tables + Task's Algorithm 1, N = 3..5
//   challenge matrixfree N [threads]         monolithic over all 10^N states, N = 3..11
//   challenge table [file]                   print the local table, export the controller
//   challenge report [maxMatrixFreeN]        full competition table
//
// Every command prints T_abs, T_ctrl, iterations, peak memory and the
// percentage of controllable states (the quantities asked on slide 16).

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "explicit_controller.hpp"
#include "factored_controller.hpp"
#include "local_table.hpp"
#include "matrix_free.hpp"
#include "metrics.hpp"
#include "ring_abstraction.hpp"
#include "ring_grid.hpp"
#include "ring_model.hpp"

namespace {

void usage() {
    std::puts(
        "usage:\n"
        "  challenge factored [N ...]              factored engine, any N >= 3\n"
        "  challenge explicit N                    explicit tables + Algorithm 1 (N = 3..5)\n"
        "  challenge matrixfree N [threads]        all 10^N states, bitset (N = 3..11)\n"
        "  challenge table [controller.txt]        local table + controller export\n"
        "  challenge report [maxMatrixFreeN]       competition table (default 8)\n");
}

int toInt(const char* s) { return std::atoi(s); }

// Factored engine for one N. The table and the synthesis do not depend on N;
// they are timed as the median of `reps` runs because one run takes µs.
CompetitionRow runFactored(const RingParams& p, int N, int reps = 101) {
    LocalTable L;
    FactoredSafetyResult R;
    const double tAbs  = medianSeconds([&] { buildLocalTableInto(p, L); }, reps);
    const double tCtrl = medianSeconds([&] { synthesizeFactoredSafetyInto(L, R); }, reps);

    CompetitionRow row;
    row.engine = "factored";
    row.N = N;
    row.Tabs = tAbs;
    row.Tctrl = tCtrl;
    row.iterations = R.iterations;
    row.controllablePct = 100.0L * controllableFraction(R, N);
    row.peakMB = peakMemoryMB();
    if (!R.full)
        std::printf("warning: %zu blocked triple(s); the factored result is only an upper "
                    "bound (|R_1|), use 'matrixfree' for the exact R*.\n", R.blockedTriples.size());
    return row;
}

// Explicit engine: stored tables (RingAbstraction) + Task's Algorithm 1.
CompetitionRow runExplicit(const RingParams& p, int N) {
    const LocalTable L = buildLocalTable(p);
    RingGrid   G(N, p);
    RingInputs U(N, p);
    RingAbstraction abs(G, U, L);

    Timer t;
    abs.build();
    const double tAbs = L.buildSeconds + t.seconds();

    const StateSet safe = fullSafeSet(G);
    t.start();
    SafetyResult S = synthesizeSafety(abs, safe);
    const double tCtrl = t.seconds();

    CompetitionRow row;
    row.engine = "explicit";
    row.N = N;
    row.Tabs = tAbs;
    row.Tctrl = tCtrl;
    row.iterations = S.iterations;
    row.controllablePct = 100.0L * (long double)S.winningSet.size() / (long double)G.num_cells;
    row.peakMB = peakMemoryMB();
    return row;
}

// Matrix-free engine: implicit transitions + one bit per state.
CompetitionRow runMatrixFree(const RingParams& p, int N, int threads) {
    const LocalTable L = buildLocalTable(p);
    long double states = 1;
    for (int i = 0; i < N; ++i) states *= kND;
    std::printf("matrix-free N=%d: allocating %.1f MB for the state bitset...\n",
                N, (double)(states / 8 / 1048576.0L));
    std::fflush(stdout);

    const MatrixFreeResult M = synthesizeSafetyMatrixFree(L, N, threads);

    CompetitionRow row;
    row.engine = "matrix-free";
    row.N = N;
    row.Tabs = L.buildSeconds;    // the only "abstraction" step: the local table
    row.Tctrl = M.seconds;        // fused successor computation + fixed point
    row.iterations = M.passes;
    row.controllablePct = 100.0L * (long double)M.controllable / (long double)M.total;
    row.peakMB = peakMemoryMB();
    return row;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) { usage(); return 1; }
        const std::string cmd = argv[1];
        const RingParams p = makeDefaultParams();

        // ── factored ─────────────────────────────────────────────────────
        if (cmd == "factored") {
            std::vector<int> Ns;
            for (int a = 2; a < argc; ++a) Ns.push_back(toInt(argv[a]));
            if (Ns.empty()) Ns = {3, 4, 5, 6, 7, 8, 9, 10, 20, 50, 100, 1000};
            std::vector<CompetitionRow> rows;
            for (int N : Ns) rows.push_back(runFactored(p, N));
            printReport(rows);
            return 0;
        }

        // ── explicit ─────────────────────────────────────────────────────
        if (cmd == "explicit" && argc >= 3) {
            printReport({runExplicit(p, toInt(argv[2]))});
            return 0;
        }

        // ── matrix-free ──────────────────────────────────────────────────
        if (cmd == "matrixfree" && argc >= 3) {
            const int threads = argc >= 4 ? toInt(argv[3]) : 0;
            printReport({runMatrixFree(p, toInt(argv[2]), threads)});
            return 0;
        }

        // ── table ────────────────────────────────────────────────────────
        if (cmd == "table") {
            const LocalTable L = buildLocalTable(p);
            const FactoredSafetyResult R = synthesizeFactoredSafety(L);
            printLocalTable(L, p, std::cout);
            std::printf("\nblocked triples: %zu  ->  %s\n", R.blockedTriples.size(),
                        R.full ? "R* = whole grid for every N (1 iteration)"
                               : "factored result not conclusive");
            if (argc >= 3) {
                if (exportController(R, p, argv[2])) std::printf("controller written to %s\n", argv[2]);
                else                                 std::printf("could not write %s\n", argv[2]);
            }
            return 0;
        }

        // ── report ───────────────────────────────────────────────────────
        if (cmd == "report") {
            const int maxMF = argc >= 3 ? toInt(argv[2]) : 8;
            std::vector<CompetitionRow> rows;
            for (int N : {3, 4, 5, 6, 7, 8, 10, 100, 1000}) rows.push_back(runFactored(p, N));
            for (int N = 3; N <= 4; ++N) rows.push_back(runExplicit(p, N));
            for (int N = 3; N <= maxMF; ++N) rows.push_back(runMatrixFree(p, N, 0));
            printReport(rows);
            return 0;
        }

        usage();
        return 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
