"""Refined (concrete) controller and closed-loop simulation.

The maximal safety controller is stored as the 1000-entry table
mask[left, self, right]; room i may use any input in
mask[q_{i-1}, q_i, q_{i+1}], independently of the other rooms' choices.
Each heater therefore only needs its own cell and its two neighbours' cells.
"""
from __future__ import annotations

import numpy as np

from compositional import synthesize
from model import Params


class SafetyController:
    def __init__(self, p: Params = Params()):
        r = synthesize(p)
        if not r.full:
            raise ValueError("no factored controller for these parameters; use explicit.py")
        self.p = p
        self.mask = r.mask
        self.u_values = np.array([float(u) for u in p.inputs])
        self._lo, self._eta = float(p.lo), float(p.eta)
        bits = (self.mask[..., None] >> np.arange(p.nu)) & 1          # [a, b, c, u]
        self._min_u = bits.argmax(-1)
        self._max_u = p.nu - 1 - bits[..., ::-1].argmax(-1)
        self._bits = bits.astype(bool)

    def cells(self, T: np.ndarray) -> np.ndarray:
        q = np.floor((T - self._lo) / self._eta).astype(np.int64)
        return np.clip(q, 0, self.p.nd - 1)

    def admissible(self, T: np.ndarray) -> np.ndarray:
        """bool[N, nu]: which input values each room may apply."""
        q = self.cells(T)
        return self._bits[np.roll(q, 1), q, np.roll(q, -1)]

    def control(self, T: np.ndarray, policy: str = "min", rng=None) -> np.ndarray:
        """Input indices. 'min' = least heating, 'max' = most, 'random' = any admissible."""
        q = self.cells(T)
        a, c = np.roll(q, 1), np.roll(q, -1)
        if policy == "min":
            return self._min_u[a, q, c]
        if policy == "max":
            return self._max_u[a, q, c]
        if policy == "random":
            rng = rng or np.random.default_rng()
            adm = self._bits[a, q, c]
            score = rng.random(adm.shape) * adm
            return score.argmax(-1)
        raise ValueError(policy)


def step(p: Params, T: np.ndarray, u: np.ndarray) -> np.ndarray:
    """Concrete dynamics, exactly as written on the slide."""
    al, be, ga = float(p.alpha), float(p.beta), float(p.gamma)
    return (T + al * (np.roll(T, -1) + np.roll(T, 1) - 2 * T)
            + be * (float(p.Te) - T) + ga * (float(p.Th) - T) * u)


def simulate(N: int, steps: int = 200, policy: str = "random", seed: int = 0,
             init: str = "random", p: Params = Params()):
    """Closed loop from an initial state in the safe box; returns (min, max) seen."""
    rng = np.random.default_rng(seed)
    ctl = SafetyController(p)
    lo, hi = float(p.lo), float(p.hi)
    if init == "random":
        T = rng.uniform(lo, hi, N)
    elif init == "corners":                       # every room at an extreme
        T = rng.choice([lo, hi], N)
    elif init == "cold":
        T = np.full(N, lo)
    elif init == "hot":
        T = np.full(N, hi)
    else:
        raise ValueError(init)
    tmin, tmax = T.min(), T.max()
    for _ in range(steps):
        u = ctl.u_values[ctl.control(T, policy, rng)]
        T = step(p, T, u)
        tmin, tmax = min(tmin, T.min()), max(tmax, T.max())
    return float(tmin), float(tmax)
