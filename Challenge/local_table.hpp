#pragma once

#include <cstdint>
#include <iosfwd>
#include "ring_model.hpp"

struct LocalEntry {
    int8_t lo  = 0;
    int8_t hi  = 0;
    bool   out = true;
};

struct LocalTable {
    LocalEntry delta[kND][kND][kND][kNU];
    bool       built = false;
    double     buildSeconds = 0;
};

LocalTable buildLocalTable(const RingParams& p);

void buildLocalTableInto(const RingParams& p, LocalTable& L);

inline const LocalEntry& localSuccessor(const LocalTable& L, int a, int b, int c, int k) {
    return L.delta[a - 1][b - 1][c - 1][k];
}

void printLocalTable(const LocalTable& L, const RingParams& p, std::ostream& os);
