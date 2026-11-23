// main.cpp — Command line for the circular-building challenge (slides 14–16).
//
//   challenge run [N ...]           synthesis for each N >= 3 (default list below)
//   challenge table [file]          print the local table, export the controller
//
// `run` prints, for every N, the quantities asked on slide 16:
// T_abs, T_ctrl, iterations, peak memory and the percentage of controllable states.

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <stdexcept>
#include <iostream>
#include <string>
#include <vector>

#include "safety_controller.hpp"
#include "local_table.hpp"
#include "metrics.hpp"
#include "ring_model.hpp"

namespace {

void usage() {
    std::puts(
        "usage:\n"
        "  challenge run [N ...]                   synthesis for each N >= 3\n"
        "  challenge table [controller.txt]        local table + controller export\n");
}

// Parses N as an unsigned 64-bit integer (3 .. 18,446,744,073,709,551,615).
// Rejects signs, non-digits, overflow and N < 3 instead of silently wrapping.
uint64_t parseN(const char* s) {
    const std::string str = s;
    if (str.empty() || str.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("N must be a positive integer, got '" + str + "'");
    errno = 0;
    const unsigned long long v = std::strtoull(s, nullptr, 10);
    if (errno == ERANGE)
        throw std::invalid_argument("N is too large (max 18446744073709551615): " + str);
    if (v < 3) throw std::invalid_argument("N must be >= 3, got " + str);
    return (uint64_t)v;
}

// One competition row for one N. The table and the synthesis do not depend on N;
// they are timed as the median of `reps` runs because one run takes µs.
CompetitionRow runChallenge(const RingParams& p, uint64_t N, int reps = 101) {
    LocalTable L;
    SafetyResult R;
    const double tAbs  = medianSeconds([&] { buildLocalTableInto(p, L); }, reps);
    const double tCtrl = medianSeconds([&] { synthesizeSafetyInto(L, R); }, reps);

    CompetitionRow row;
    row.N = N;
    row.Tabs = tAbs;
    row.Tctrl = tCtrl;
    row.iterations = R.iterations;
    row.controllablePct = 100.0L * controllableFraction(R, N);
    row.peakMB = peakMemoryMB();
    if (!R.full)
        std::printf("warning: %zu blocked triple(s); the result is only an upper "
                    "bound (|R_1|), not the exact R*.\n", R.blockedTriples.size());
    return row;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) { usage(); return 1; }
        const std::string cmd = argv[1];
        const RingParams p = makeDefaultParams();

        // ── run ──────────────────────────────────────────────────────────
        if (cmd == "run") {
            std::vector<uint64_t> Ns;
            for (int a = 2; a < argc; ++a) Ns.push_back(parseN(argv[a]));
            if (Ns.empty()) Ns = {3, 4, 5, 6, 7, 8, 9, 10, 20, 50, 100, 1000};
            std::vector<CompetitionRow> rows;
            for (uint64_t N : Ns) rows.push_back(runChallenge(p, N));
            printReport(rows);
            return 0;
        }

        // ── table ────────────────────────────────────────────────────────
        if (cmd == "table") {
            const LocalTable L = buildLocalTable(p);
            const SafetyResult R = synthesizeSafety(L);
            printLocalTable(L, p, std::cout);
            std::printf("\nblocked triples: %zu  ->  %s\n", R.blockedTriples.size(),
                        R.full ? "R* = whole grid for every N (1 iteration)"
                               : "result not conclusive");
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
