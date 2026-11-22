// local_table.cpp — Construction of the local transition table (the factored abstraction).

#include "local_table.hpp"
#include "metrics.hpp"
#include <algorithm>
#include <ostream>
#include <stdexcept>

void buildLocalTableInto(const RingParams& p, LocalTable& L) {
    if (!p.finalized)
        throw std::invalid_argument("buildLocalTable: call finalizeParams() first");
    if (!isMonotone(p))
        throw std::invalid_argument("buildLocalTable: the system is not monotone, "
                                    "the corner over-approximation is not valid");

    const int64_t top = (int64_t)kND * kMICRO;   // upper bound of X in micro cell units

    Timer timer;
    for (int a = 1; a <= kND; ++a)            // left neighbour cell
    for (int b = 1; b <= kND; ++b)            // own cell
    for (int c = 1; c <= kND; ++c)            // right neighbour cell
    for (int k = 0; k < kNU; ++k) {           // local input
        LocalEntry& e = L.delta[a - 1][b - 1][c - 1][k];

        // Cell j covers coordinates [j−1, j]. By monotonicity the reachable
        // interval is spanned by the lowest corner (a−1, b−1, c−1) and the
        // highest corner (a, b, c).
        const int64_t zlo = roomNextCellUnits(p, a - 1, b - 1, c - 1, k);
        const int64_t zhi = roomNextCellUnits(p, a,     b,     c,     k);

        // Leaving [Tmin, Tmax] on either side → successor is HORS.
        if (zlo < 0 || zhi > top) {
            e.out = true;
            e.lo = e.hi = 0;
            continue;
        }

        // Cells are CLOSED: a bound exactly on a boundary touches both cells
        // (conservative choice, keeps the abstraction sound).
        //   first touched cell (0-based) = ceil(zlo / M) − 1, clipped at 0
        //   last  touched cell (0-based) = floor(zhi / M),    clipped at kND−1
        const int64_t lo0 = (zlo == 0) ? 0 : (zlo - 1) / kMICRO;
        const int64_t hi0 = std::min<int64_t>(kND - 1, zhi / kMICRO);
        e.out = false;
        e.lo  = (int8_t)(lo0 + 1);   // back to 1-based cells
        e.hi  = (int8_t)(hi0 + 1);
    }
    L.buildSeconds = timer.seconds();
    L.built = true;
}

LocalTable buildLocalTable(const RingParams& p) {
    LocalTable L;
    buildLocalTableInto(p, L);
    return L;
}

void printLocalTable(const LocalTable& L, const RingParams& p, std::ostream& os) {
    os << "# left self right | successor range of the room for u = ";
    for (int k = 0; k < kNU; ++k) os << p.uValues[k] << (k + 1 < kNU ? ", " : "\n");
    for (int a = 1; a <= kND; ++a)
    for (int b = 1; b <= kND; ++b)
    for (int c = 1; c <= kND; ++c) {
        os << a << ' ' << b << ' ' << c << " |";
        for (int k = 0; k < kNU; ++k) {
            const LocalEntry& e = localSuccessor(L, a, b, c, k);
            if (e.out) os << "  OUT    ";
            else       os << "  [" << (int)e.lo << ',' << (int)e.hi << "] ";
        }
        os << '\n';
    }
}
