#pragma once

#include <array>
#include <cstdint>
#include <cmath>
using namespace std;

constexpr double PI = 3.14159265358979323846;

struct Grid {
    array<double, 3> lo = {0.0, 0.0, -PI};
    array<double, 3> hi = {10.0, 10.0, PI};
    array<int, 3>    n  = {100, 100, 30};

    array<double, 3> cell_size;

    int64_t num_cells;
    int64_t total_states;

    static constexpr int64_t HORS = 0;

    Grid() {
        num_cells = 1;
        for (int d = 0; d < 3; d++) {
            cell_size[d] = (hi[d] - lo[d]) / n[d];
            num_cells *= n[d];
        }
        total_states = num_cells + 1;
    }

    int64_t cellIndex(const array<double, 3>& x) const {
        int64_t idx = 0;
        int64_t stride = 1;
        for (int d = 0; d < 3; d++) {
            if (x[d] < lo[d] || x[d] > hi[d]) {
                return HORS;
            }
            int i = (int)floor((x[d] - lo[d]) / cell_size[d]);
            if (i == n[d]) {
                i = n[d] - 1;
            }
            idx += i * stride;
            stride *= n[d];
        }
        return idx + 1;
    }

    void cellBounds(const array<int, 3>& i, array<double, 3>& lower, array<double, 3>& upper) const {
        for (int d = 0; d < 3; d++) {
            lower[d] = lo[d] + i[d] * cell_size[d];
            upper[d] = lo[d] + (i[d] + 1) * cell_size[d];
        }
    }
};

struct Inputs {
    array<double,2> lo={0.25, -1.0};
    array<double,2> hi={1.0,   1.0};
    array<int,2>    m={3, 5};
    array<double,2> pas;
    int num_inputs;

    Inputs() {
        num_inputs=1;
        for (int i=0;i<2;i++){
            pas[i] =(hi[i]-lo[i])/(m[i] - 1);
            num_inputs*=m[i];
        }
    }
    array<double,2> concretisation(int val) const{
        array<double,2> u;
        int reste=val;
        for (int i=0;i<2;i++){
            int j=reste%m[i];
            reste/=m[i];
            u[i]=lo[i]+j*pas[i];
        }
        return u;
    }
};
