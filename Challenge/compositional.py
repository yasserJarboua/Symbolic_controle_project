"""Factored (compositional) abstraction and safety synthesis, for any N >= 3.

Key facts (proved in README.md):

1. Room i's successor depends only on (q_{i-1}, q_i, q_{i+1}, u_i), and the
   monotone over-approximation of a cell box is itself a box.  So the
   monolithic transition relation is exactly a product

        Post(q, u) = prod_i  delta(q_{i-1}, q_i, q_{i+1}, u_i)

   and, by ring symmetry, ONE table delta with nd^3 * nu = 3000 entries
   represents the full 10^N-state, 3^N-input abstraction for every N.

2. First iteration of the safety fixed point from W0 = Q (all cells):
   Post(q, u) inside Q  <=>  every local interval is safe.  So

        W1 = { q : mask(q_{i-1}, q_i, q_{i+1}) != 0 for all i },
        mask(a, b, c) = { u : delta(a, b, c, u) safe }.

   If mask is non-empty for all nd^3 triples then W1 = Q = W0: the fixed point
   is reached, every state is controllable, and the maximal (most permissive)
   safety controller is  C(q) = prod_i mask(q_{i-1}, q_i, q_{i+1}).
   The proof is the exhaustive check of 1000 triples and is independent of N.

If some triple has an empty mask the fixed point is not a product set and this
engine reports it (use explicit.py, which handles the general case).
"""
from __future__ import annotations

import time
from dataclasses import dataclass

import numpy as np

from model import Params, UNSAFE, local_table


@dataclass
class FactoredResult:
    lo: np.ndarray          # local abstraction, [u, left, self, right]
    hi: np.ndarray
    mask: np.ndarray        # [left, self, right] -> bitmask of safe inputs
    full: bool              # True: maximal invariant set is the whole grid
    iterations: int
    t_abs: float
    t_ctrl: float
    blocked_triples: int    # triples with no safe input (0 when full)

    def controllable_states(self, N: int) -> int:
        if not self.full:
            raise ValueError("fixed point is not the full grid; use explicit.py")
        return self.mask.shape[0] ** N

    def controllable_percent(self, N: int) -> float:
        self.controllable_states(N)
        return 100.0

    def admissible_joint_inputs(self, q) -> int:
        """Number of safe joint inputs at symbolic state q (tuple of cells)."""
        q = np.asarray(q)
        m = self.mask[np.roll(q, 1), q, np.roll(q, -1)]
        return int(np.prod([bin(int(x)).count("1") for x in m]))


def build_abstraction(p: Params):
    t0 = time.perf_counter()
    lo, hi = local_table(p)
    return lo, hi, time.perf_counter() - t0


def synthesize(p: Params = Params()) -> FactoredResult:
    lo, hi, t_abs = build_abstraction(p)
    t0 = time.perf_counter()
    safe = lo != UNSAFE                                   # [u, a, b, c]
    weights = (1 << np.arange(p.nu, dtype=np.uint8))[:, None, None, None]
    mask = (safe * weights).sum(axis=0).astype(np.uint8)
    blocked = int((mask == 0).sum())
    t_ctrl = time.perf_counter() - t0
    return FactoredResult(lo, hi, mask, blocked == 0, 1, t_abs, t_ctrl, blocked)


if __name__ == "__main__":
    r = synthesize()
    print(f"local abstraction: {r.lo.size} entries, T_abs = {r.t_abs*1e6:.0f} us")
    print(f"synthesis: T_ctrl = {r.t_ctrl*1e6:.0f} us, iterations = {r.iterations}")
    print("maximal invariant set = full grid for every N >= 3:", r.full)
