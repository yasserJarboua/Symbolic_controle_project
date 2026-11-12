#pragma once
// Abstraction par boites : meme logique que robot.py, branchee sur Grid / Inputs.
//
// CONVENTIONS (compatibles avec le papier)
//   cellule 0 = "hors de X" (etat puits / sink state)
//   cellules 1..numCells = cellules valides de la grille
//   flat interne (0-based) = i0 + n0*(i1 + n1*i2), stocke en 0..numCells-1
//   index papier = flat + 1
//   commande: val  = j1 + m1*j2                (u1 varie le plus vite)
#include <vector>
#include <array>
#include <cmath>
#include <cstdint>
#include "grid.hpp"
#include "inputs.hpp"
#include "controller.hpp"             

struct BoxAbstraction {

    static constexpr double T   = 1.0;
    static constexpr double WMAX = 0.05;     
    static constexpr double EPS  = 1e-9;      // tolerance 

    const Grid&   G;
    const Inputs& U;
    int64_t nCells;
    int     nU;

    
    std::vector<int16_t> LO, HI;   
    std::vector<uint8_t> VALID;    

    BoxAbstraction(const Grid& g, const Inputs& u)
        : G(g), U(u), nCells(g.num_cells), nU(u.num_inputs) {}

   
    // Convert 1-based paper index to (i0,i1,i2) grid coordinates
    std::array<int,3> cellule(int64_t paperIdx) const {
        int64_t f = paperIdx - 1;  // back to 0-based internal flat
        std::array<int,3> i;
        i[0] = (int)(f % G.n[0]);  f /= G.n[0];
        i[1] = (int)(f % G.n[1]);  f /= G.n[1];
        i[2] = (int)f;
        return i;
    }
    // Convert (i0,i1,i2) to 1-based paper index
    int64_t flat(int a, int b, int c) const {
        return 1 + a + (int64_t)G.n[0] * (b + (int64_t)G.n[1] * c);
    }


    std::array<double,3> demiLargeur(const std::array<double,2>& u) const {
        double dx0 = G.cell_size[0]/2, dx1 = G.cell_size[1]/2, dx2 = G.cell_size[2]/2;
        double a = T * std::fabs(u[0]);
        return { dx0 + a*dx2 + T*WMAX,
                 dx1 + a*dx2 + T*WMAX,
                 dx2 +          T*WMAX };
    }

    
    void build() {
        LO.assign((size_t)nCells * nU * 3, 0);
        HI.assign((size_t)nCells * nU * 3, 0);
        VALID.assign((size_t)nCells * nU, 0);

        // tout ce qui ne depend que de u est calcule une seule fois
        std::vector<std::array<double,2>> uu(nU);
        std::vector<std::array<double,3>> dev(nU);
        for (int k = 0; k < nU; k++) {
            uu[k]  = U.concretisation(k);
            dev[k] = demiLargeur(uu[k]);
        }
        #pragma omp parallel for schedule(static)
        for (int64_t c = 0; c < nCells; c++) {
            // c is 0-based internal index; paper index is c+1
            auto i = cellule(c + 1);  // cellule expects 1-based paper index
            double ctr[3];
            for (int d = 0; d < 3; d++) ctr[d] = G.lo[d] + (i[d] + 0.5) * G.cell_size[d];

            for (int k = 0; k < nU; k++) {
                const auto& u = uu[k];
                double img[3] = {
                    ctr[0] + T * (u[0] * std::cos(ctr[2])),
                    ctr[1] + T * (u[0] * std::sin(ctr[2])),
                    ctr[2] + T * (u[1]) };
                size_t base = ((size_t)c * nU + k) * 3;
                int lo[3], hi[3];
                for (int d = 0; d < 3; d++) {
                    lo[d] = (int)std::floor((img[d] - dev[k][d] - G.lo[d]) / G.cell_size[d] - EPS);
                    hi[d] = (int)std::ceil ((img[d] + dev[k][d] - G.lo[d]) / G.cell_size[d] + EPS) - 1;
                    LO[base + d] = (int16_t)lo[d];
                    HI[base + d] = (int16_t)hi[d];
                }
                bool ok = lo[0] >= 0 && hi[0] < G.n[0] && lo[1] >= 0 && hi[1] < G.n[1];
                VALID[(size_t)c * nU + k] = ok;
            }
        }
    }

    // ---------- successeurs de (cellule c, commande k) ----------
    // c is a 1-based paper index (0 = hors)
    void successeurs(int64_t c, int k, std::vector<int>& out) const {
        out.clear();
        int64_t ci = c - 1;  // convert to 0-based internal index
        size_t kk = (size_t)ci * nU + k;
        if (!VALID[kk]) { out.push_back((int)Grid::HORS); return; }  // 0 = hors
        const int16_t* lo = &LO[kk * 3];
        const int16_t* hi = &HI[kk * 3];
        int n2 = G.n[2];
        // x3 : l'angle fait le tour (si la plage depasse n2 cellules, on prend tout)
        int w3 = hi[2] - lo[2] + 1;
        if (w3 > n2) w3 = n2;
        for (int a = lo[0]; a <= hi[0]; a++)
            for (int b = lo[1]; b <= hi[1]; b++)
                for (int t = 0; t < w3; t++) {
                    int cc = ((lo[2] + t) % n2 + n2) % n2;
                    out.push_back((int)flat(a, b, cc));  // flat returns 1-based
                }
    }

};

