"""Monolithic explicit-state baseline: enumerates all nd^N symbolic states.

Independent of compositional.py (it never touches the local table): every
state's successor box is computed directly from the integer dynamics.  It
handles the general case (fixed point strictly smaller than the grid) and is
used to cross-validate the factored engine and to show the curse of
dimensionality.

Storage: per (input value, room, state) the successor cell range [lo, hi] as
uint8, i.e. 2 * nu * N * nd^N bytes.  The joint successor of (q, u) is the box
prod_i [lo[u_i, i, q], hi[u_i, i, q]].
"""
from __future__ import annotations

import time
from dataclasses import dataclass
from itertools import product

import numpy as np

from model import Params, UNSAFE, integer_model, successor_cells


@dataclass
class ExplicitAbstraction:
    N: int
    nd: int
    nu: int
    lo: np.ndarray   # [u, room, state]
    hi: np.ndarray
    t_abs: float


@dataclass
class ExplicitResult:
    W: np.ndarray            # bool[nd^N], maximal controlled invariant set
    iterations: int
    t_ctrl: float
    witness: np.ndarray | None   # one safe joint-input index per state (-1 if none)
    local_mask: np.ndarray | None  # [room, state] safe-input bitmask when W is the full grid

    @property
    def controllable_percent(self) -> float:
        return 100.0 * float(self.W.mean())


def build_abstraction(p: Params, N: int, chunk: int = 1 << 20) -> ExplicitAbstraction:
    if N < 3:
        raise ValueError("the ring model needs N >= 3")
    t0 = time.perf_counter()
    im = integer_model(p)
    nd, nu = im.nd, im.nu
    S = nd ** N
    lo = np.empty((nu, N, S), dtype=np.uint8)
    hi = np.empty((nu, N, S), dtype=np.uint8)
    pw = (nd ** np.arange(N - 1, -1, -1, dtype=np.int64))[:, None]
    for start in range(0, S, chunk):
        stop = min(S, start + chunk)
        d = (np.arange(start, stop, dtype=np.int64)[None, :] // pw) % nd   # [room, state]
        nb = np.roll(d, 1, axis=0) + np.roll(d, -1, axis=0)
        for u in range(nu):
            Zlo = im.C[u] * d + im.A * nb + im.K[u]
            Zhi = Zlo + im.C[u] + 2 * im.A
            l, h, safe = successor_cells(im, Zlo, Zhi)
            if int((h - l)[safe].max(initial=0)) > 1:
                raise NotImplementedError("successor box wider than 2 cells per room")
            lo[u, :, start:stop] = np.where(safe, l, UNSAFE)
            hi[u, :, start:stop] = np.where(safe, h, UNSAFE)
    return ExplicitAbstraction(N, nd, nu, lo, hi, time.perf_counter() - t0)


def synthesize(ab: ExplicitAbstraction, W0: np.ndarray | None = None) -> ExplicitResult:
    """Maximal safety fixed point  W <- { q in W : exists u, Post(q, u) inside W }.

    W0 (optional bool[nd^N]) restricts the safe set to a subset of the grid.
    """
    t0 = time.perf_counter()
    N, nd, nu = ab.N, ab.nd, ab.nu
    S = nd ** N
    safe = ab.lo != UNSAFE                                    # [u, room, state]
    local_mask = (safe * (1 << np.arange(nu, dtype=np.uint8))[:, None, None]).sum(0).astype(np.uint8)
    locally_ok = (local_mask != 0).all(axis=0)                # some input keeps every room in range
    pw = nd ** np.arange(N - 1, -1, -1, dtype=np.int64)
    joint_inputs = list(product(range(nu), repeat=N))

    W = np.ones(S, dtype=bool) if W0 is None else W0.astype(bool).copy()
    witness = None
    it = 0
    while True:
        it += 1
        if W.all():
            # Post inside the full grid <=> every room's interval is in range.
            newW = locally_ok.copy()
        else:
            cand = np.flatnonzero(W & locally_ok)
            found = np.zeros(cand.size, dtype=bool)
            witness = np.full(S, -1, dtype=np.int32)
            for ju, u in enumerate(joint_inputs):
                rem = np.flatnonzero(~found)
                if rem.size == 0:
                    break
                st = cand[rem]
                ok = np.ones(st.size, dtype=bool)
                for i in range(N):
                    ok &= safe[u[i], i, st]
                st, rem = st[ok], rem[ok]
                if st.size == 0:
                    continue
                base = np.zeros(st.size, dtype=np.int64)
                ext = []
                for i in range(N):
                    l = ab.lo[u[i], i, st].astype(np.int64)
                    base += l * pw[i]
                    ext.append((ab.hi[u[i], i, st].astype(np.int64) - l) * pw[i])
                good = np.ones(st.size, dtype=bool)
                for bits in range(1 << N):                    # every cell of the box
                    idx = base.copy()
                    for i in range(N):
                        if bits >> i & 1:
                            idx += ext[i]
                    good &= W[idx]
                found[rem[good]] = True
                witness[st[good]] = ju
            newW = np.zeros(S, dtype=bool)
            newW[cand[found]] = True
        if np.array_equal(newW, W):
            break
        W = newW
    full = bool(W.all())
    return ExplicitResult(W, it, time.perf_counter() - t0,
                          None if full else witness,
                          local_mask if full else None)


if __name__ == "__main__":
    import sys
    N = int(sys.argv[1]) if len(sys.argv) > 1 else 4
    ab = build_abstraction(Params(), N)
    r = synthesize(ab)
    print(f"N={N}: T_abs={ab.t_abs:.3f}s T_ctrl={r.t_ctrl:.3f}s "
          f"iterations={r.iterations} controllable={r.controllable_percent:.2f}%")
