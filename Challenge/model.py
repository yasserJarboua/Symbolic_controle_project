"""Circular-building thermal model and its exact local symbolic abstraction.

Dynamics (room i of N, circular indexing):

    T_i+ = T_i + alpha (T_{i+1} + T_{i-1} - 2 T_i) + beta (Te - T_i) + gamma (Th - T_i) u_i
         = c(u_i) T_i + alpha (T_{i-1} + T_{i+1}) + k(u_i)

    c(u) = 1 - 2 alpha - beta - gamma u,     k(u) = beta Te + gamma Th u

Every coefficient is a decimal, so the whole abstraction is computed in exact
integer arithmetic: no floating point decides whether a transition exists.
(That matters: e.g. T_i = 19, T_{i-1} + T_{i+1} = 40, u = 0 gives exactly 19.0,
a cell boundary.)

Cell coordinates: T = lo + j * eta with eta = (hi - lo) / nd.  Cell a of a room
is [a, a + 1] in j-units.  In j-units the successor of a point is

    z = c(u) j_i + alpha (j_{i-1} + j_{i+1}) + kappa(u)
    kappa(u) = (-(beta + gamma u) lo + beta Te + gamma Th u) / eta

and Z = D * z is an integer whenever the j's are integers (D = common
denominator).
"""
from __future__ import annotations

from dataclasses import dataclass
from fractions import Fraction as F
from math import lcm

import numpy as np

UNSAFE = 255  # marker in uint8 successor tables


@dataclass(frozen=True)
class Params:
    """Problem data. The defaults are the fixed competition instance."""
    alpha: F = F(45, 100)
    beta: F = F(45, 1000)
    gamma: F = F(9, 100)
    Te: F = F(-1)
    Th: F = F(50)
    lo: F = F(17)
    hi: F = F(22)
    nd: int = 10
    inputs: tuple = (F(0), F(3, 10), F(6, 10))

    @property
    def nu(self) -> int:
        return len(self.inputs)

    @property
    def eta(self) -> F:
        return (self.hi - self.lo) / self.nd

    def c(self, u: F) -> F:
        return 1 - 2 * self.alpha - self.beta - self.gamma * u

    def k(self, u: F) -> F:
        return self.beta * self.Te + self.gamma * self.Th * u


@dataclass(frozen=True)
class IntModel:
    """Integer form: Z_lo = C[u] * j_self + A * (j_left + j_right) + K[u]."""
    D: int
    C: tuple
    A: int
    K: tuple
    nd: int
    nu: int


def integer_model(p: Params) -> IntModel:
    cs = [p.c(u) for u in p.inputs]
    if min(cs) < 0 or p.alpha < 0:
        raise ValueError(
            "system is not monotone (needs 1 - 2 alpha - beta - gamma u >= 0); "
            "corner trajectories would not bound the reachable set")
    kappas = [(-(p.beta + p.gamma * u) * p.lo + p.k(u)) / p.eta for u in p.inputs]
    D = lcm(*(x.denominator for x in cs + kappas + [F(p.alpha)]))
    return IntModel(
        D=D,
        C=tuple(int(c * D) for c in cs),
        A=int(p.alpha * D),
        K=tuple(int(k * D) for k in kappas),
        nd=p.nd,
        nu=p.nu,
    )


def successor_cells(im: IntModel, Zlo, Zhi):
    """Cells hit by the reach interval [Zlo, Zhi] / D (closed cells).

    Returns (lo_cell, hi_cell, safe).  The interval is safe iff it lies inside
    [0, nd].  Cells are closed, as on the slides ([17,19], [19,21], ...): a
    bound that falls exactly on a cell boundary reaches both adjacent cells.
    """
    D, nd = im.D, im.nd
    safe = (Zlo >= 0) & (Zhi <= nd * D)
    lo_cell = np.maximum(0, -((-Zlo) // D) - 1)   # ceil(Zlo / D) - 1
    hi_cell = np.minimum(nd - 1, Zhi // D)        # floor(Zhi / D)
    return lo_cell, hi_cell, safe


def local_table(p: Params):
    """Local transition table of one room: the whole abstraction, for every N.

    lo[u, a, b, c], hi[u, a, b, c]: successor cell range of a room in cell b
    whose left / right neighbours are in cells a / c, under input index u
    (UNSAFE if the reach interval leaves the safe set).

    The system is monotone, so the reach set of the cell box is tightly
    enclosed by the images of its lower and upper corners.
    """
    im = integer_model(p)
    j = np.arange(im.nd, dtype=np.int64)
    a, b, c = j[:, None, None], j[None, :, None], j[None, None, :]
    lo = np.empty((im.nu, im.nd, im.nd, im.nd), dtype=np.uint8)
    hi = np.empty_like(lo)
    for u in range(im.nu):
        Zlo = im.C[u] * b + im.A * (a + c) + im.K[u]
        Zhi = Zlo + im.C[u] + 2 * im.A          # upper corner: every j + 1
        l, h, safe = successor_cells(im, Zlo, Zhi)
        lo[u] = np.where(safe, l, UNSAFE)
        hi[u] = np.where(safe, h, UNSAFE)
    return lo, hi
