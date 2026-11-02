#pragma once
#include <array>
#include <cstdint>
#include <cmath>
using namespace std;

constexpr double PI=3.14159265358979323846;

struct Grid {
    array<double,3> lo={0.0,0.0,-PI};
    array<double,3> hi={10.0,10.0,PI};
    array<int,3> n={100,100,30};

    array<double,3> eta;

    int64_t numCells;   
    int64_t hors;     

    Grid(){
        numCells=1;
        for (int d=0;d<3;d++){
            eta[d]=(hi[d]-lo[d])/n[d];
            numCells*=n[d];
        }
        hors=numCells;
    }
    int64_t cellIndex(const array<double,3>& x) const{
        int64_t idx=0;
        int64_t poids=1;
        for (int d=0;d<3;d++){
            if (x[d]<lo[d] || x[d]>hi[d]){
                return hors;
            }
            int i=(int) floor((x[d]-lo[d])/eta[d]);
            if (i == n[d]){
                i = n[d]-1;
            }
            idx+=i*poids;
            poids*=n[d];
        }
        return idx;
    }
    void bornes(const array<int,3>& i,array<double,3>& bas,array<double,3>& haut) const{
        for (int j=0;j<3;j++){
            bas[j]=lo[j]+i[j]*eta[j];
            haut[j]=lo[j]+(i[j]+1)*eta[j];
        }
    }
};