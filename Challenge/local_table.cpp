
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

    const int64_t top = (int64_t)kND * kMICRO;

    Timer timer;
    for (int a = 1; a <= kND; ++a)
    for (int b = 1; b <= kND; ++b)
    for (int c = 1; c <= kND; ++c)
    for (int k = 0; k < kNU; ++k) {
        LocalEntry& e = L.delta[a - 1][b - 1][c - 1][k];

        const int64_t zlo = roomNextCellUnits(p, a - 1, b - 1, c - 1, k);
        const int64_t zhi = roomNextCellUnits(p, a,     b,     c,     k);

        if (zlo < 0 || zhi > top) {
            e.out = true;
            e.lo = e.hi = 0;
            continue;
        }

        const bool neighboursReachTop = (p.A    == 0) || (a == kND && c == kND);
        const bool selfReachesTop     = (p.C[k] == 0) || (b == kND);
        const bool topReached         = neighboursReachTop && selfReachesTop;

        const int64_t lo0 = std::min<int64_t>(kND - 1, zlo / kMICRO);
        const int64_t hiRaw = topReached ? zhi / kMICRO
                                         : (zhi == 0 ? 0 : (zhi - 1) / kMICRO);
        const int64_t hi0 = std::min<int64_t>(kND - 1, hiRaw);
        e.out = false;
        e.lo  = (int8_t)(lo0 + 1);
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
