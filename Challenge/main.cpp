// main.cpp — Command line for the circular-building challenge (slides 14–16).
//
//   challenge factored [N ...]      factored method, any N >= 3 (default list below)
//   challenge table [file]          print the local table, export the controller
//
// `factored` prints, for every N, the quantities asked on slide 16:
// T_abs, T_ctrl, iterations, peak memory and the percentage of controllable states.

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "factored_controller.hpp"
#include "local_table.hpp"
#include "metrics.hpp"
#include "ring_model.hpp"

namespace {

void usage() {
    std::puts(
        "usage:\n"
        "  challenge factored [N ...]              factored method, any N >= 3\n"
        "  challenge table [controller.txt]        local table + controller export\n");
}

int toInt(const char* s) { return std::atoi(s); }

// Factored method for one N. The table and the synthesis do not depend on N;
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
                    "bound (|R_1|), not the exact R*.\n", R.blockedTriples.size());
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

        usage();
        return 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
