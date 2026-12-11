#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "local_table.hpp"

struct SafetyResult {
    uint8_t mask[kND][kND][kND] = {};
    bool    full = false;
    int     iterations = 0;
    std::vector<std::array<int, 3>> blockedTriples;
    double  synthSeconds = 0;
};

SafetyResult synthesizeSafety(const LocalTable& L);

void synthesizeSafetyInto(const LocalTable& L, SafetyResult& R);

inline uint8_t localMask(const SafetyResult& R, int a, int b, int c) {
    return R.mask[a - 1][b - 1][c - 1];
}

long double controllableFraction(const SafetyResult& R, uint64_t N);

bool exportController(const SafetyResult& R, const RingParams& p, const std::string& file);
