#pragma once
#include <array>
#include <cstdint>
using namespace std;

struct Inputs{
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