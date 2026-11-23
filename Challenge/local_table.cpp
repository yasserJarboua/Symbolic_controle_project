// local_table.cpp — Construction of the local transition table (the abstraction).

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

        // Cell d (1-based) covers coordinates [d−1, d[ (half-open), except the
        // last cell [kND−1, kND] which is closed. By monotonicity the reachable
        // set lies between the lowest corner (a−1, b−1, c−1), which is reached,
        // and the highest corner (a, b, c), which is NOT reached unless every
        // coordinate that actually influences the room sits in the closed last
        // cell.
        const int64_t zlo = roomNextCellUnits(p, a - 1, b - 1, c - 1, k);
        const int64_t zhi = roomNextCellUnits(p, a,     b,     c,     k);

        // Leaving [Tmin, Tmax] on either side → successor is HORS.
        // (The safe set is closed: a value exactly equal to Tmax is safe.)
        if (zlo < 0 || zhi > top) {
            e.out = true;
            e.lo = e.hi = 0;
            continue;
        }

        // Is the supremum zhi attained?  The map is strictly increasing in a
        // coordinate whose coefficient is > 0, and that coordinate can reach its
        // upper edge only in the closed last cell.
        const bool neighboursReachTop = (p.A    == 0) || (a == kND && c == kND);
        const bool selfReachesTop     = (p.C[k] == 0) || (b == kND);
        const bool topReached         = neighboursReachTop && selfReachesTop;

        // Reachable set = [zlo, zhi[  (or [zlo, zhi] if topReached).
        // With half-open cells a value z lies in 0-based cell floor(z / M):
        //   first touched cell = floor(zlo / M)                       (zlo reached)
        //   last  touched cell = ceil(zhi / M) − 1 = (zhi − 1) / M    (zhi excluded)
        //                        floor(zhi / M)                       (zhi reached)
        // both clipped at kND−1, because the value Tmax belongs to the last cell.
        const int64_t lo0 = std::min<int64_t>(kND - 1, zlo / kMICRO);
        const int64_t hiRaw = topReached ? zhi / kMICRO
                                         : (zhi == 0 ? 0 : (zhi - 1) / kMICRO);
        const int64_t hi0 = std::min<int64_t>(kND - 1, hiRaw);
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
