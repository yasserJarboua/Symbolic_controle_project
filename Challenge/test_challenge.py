"""Tests. Run:  python test_challenge.py   (also collectable by pytest)."""
from __future__ import annotations

from fractions import Fraction as F
from itertools import product
from math import ceil, floor

import numpy as np

import compositional
import explicit
from controller import SafetyController, simulate
from model import Params, UNSAFE, local_table

BASE = Params()
# Variants whose fixed point is NOT the full grid (exercise the general path).
VARIANTS = {
    "no_mid_input": Params(inputs=(F(0), F(6, 10))),
    "cold_outside": Params(Te=F(-30)),
    "weak_heater": Params(Th=F(30)),
    "only_off_or_low": Params(inputs=(F(0), F(3, 10)), Te=F(-12)),
}


# ---------- independent reference: Fractions, straight from the slide formula ----------
def ref_post(p: Params, q, u):
    """Successor box of cell q under joint input u, or None if it leaves the safe set."""
    N = len(q)
    lo = [p.lo + p.eta * j for j in q]
    hi = [x + p.eta for x in lo]
    box = []
    for i in range(N):
        def f(T):
            return (T[i] + p.alpha * (T[(i + 1) % N] + T[i - 1] - 2 * T[i])
                    + p.beta * (p.Te - T[i]) + p.gamma * (p.Th - T[i]) * u[i])
        a, b = f(lo), f(hi)
        if a < p.lo or b > p.hi:
            return None
        za, zb = (a - p.lo) / p.eta, (b - p.lo) / p.eta
        box.append(range(max(0, ceil(za) - 1), min(p.nd - 1, floor(zb)) + 1))
    return box


def ref_fixed_point(p: Params, N: int, W0=None):
    states = list(product(range(p.nd), repeat=N))
    posts = {q: [b for u in product(p.inputs, repeat=N) if (b := ref_post(p, q, u))] for q in states}
    W = set(states) if W0 is None else set(W0)
    it = 0
    while True:
        it += 1
        new = {q for q in W if any(all(c in W for c in product(*b)) for b in posts[q])}
        if new == W:
            return W, it
        W = new


def as_set(Wbool, nd, N):
    return {tuple(int(x) for x in np.unravel_index(i, (nd,) * N)) for i in np.flatnonzero(Wbool)}


# ---------------------------------- tests ----------------------------------
def test_monotone_corners_are_tight():
    """Random points of a cell land inside the corner-image interval."""
    rng = np.random.default_rng(1)
    p = BASE
    for _ in range(2000):
        a, b, c = rng.integers(0, p.nd, 3)
        u = rng.integers(0, p.nu)
        t = [float(p.lo) + float(p.eta) * (j + rng.random()) for j in (a, b, c)]
        nxt = (float(p.c(p.inputs[u])) * t[1] + float(p.alpha) * (t[0] + t[2]) + float(p.k(p.inputs[u])))
        lo_pt = [p.lo + p.eta * j for j in (a, b, c)]
        f = lambda T: p.c(p.inputs[u]) * T[1] + p.alpha * (T[0] + T[2]) + p.k(p.inputs[u])
        assert float(f(lo_pt)) - 1e-9 <= nxt <= float(f([x + p.eta for x in lo_pt])) + 1e-9


def test_local_table_matches_reference():
    p = BASE
    lo, hi = local_table(p)
    for a, b, c in product(range(p.nd), repeat=3):
        for ui, u in enumerate(p.inputs):
            T_lo = [p.lo + p.eta * j for j in (a, b, c)]
            T_hi = [x + p.eta for x in T_lo]
            f = lambda T: (T[1] + p.alpha * (T[0] + T[2] - 2 * T[1])
                           + p.beta * (p.Te - T[1]) + p.gamma * (p.Th - T[1]) * u)
            x, y = f(T_lo), f(T_hi)
            if x < p.lo or y > p.hi:
                assert lo[ui, a, b, c] == UNSAFE
            else:
                za, zb = (x - p.lo) / p.eta, (y - p.lo) / p.eta
                assert lo[ui, a, b, c] == max(0, ceil(za) - 1)
                assert hi[ui, a, b, c] == min(p.nd - 1, floor(zb))


def test_boundary_hit_is_exact():
    """T=19, neighbours sum 40, u=0 -> exactly 19.0: both adjacent cells reached."""
    lo, hi = local_table(BASE)
    assert BASE.c(F(0)) * 19 + BASE.alpha * 40 + BASE.k(F(0)) == 19
    # cell 4 = [19, 19.5]; neighbours in cells 6 = [20, 20.5] (sum of lower corners 40)
    assert lo[0, 6, 4, 6] == 3 and hi[0, 6, 4, 6] >= 4


def test_baseline_full_and_matches_explicit():
    r = compositional.synthesize(BASE)
    assert r.full and r.blocked_triples == 0
    for N in (3, 4, 5):
        ab = explicit.build_abstraction(BASE, N)
        e = explicit.synthesize(ab)
        assert e.W.all() and e.iterations == 1
        # the maximal controller is identical: same per-room safe-input masks
        q = np.indices((BASE.nd,) * N).reshape(N, -1)
        fact = r.mask[np.roll(q, 1, 0), q, np.roll(q, -1, 0)]
        assert np.array_equal(fact, e.local_mask)


def test_baseline_matches_bruteforce_reference():
    W, it = ref_fixed_point(BASE, 3)
    assert len(W) == 1000 and it == 1


def test_parameter_variants_match_reference():
    for name, p in VARIANTS.items():
        Wref, _ = ref_fixed_point(p, 3)
        e = explicit.synthesize(explicit.build_abstraction(p, 3))
        assert as_set(e.W, p.nd, 3) == Wref, name
        fr = compositional.synthesize(p)
        assert fr.full == (len(Wref) == p.nd ** 3), name   # here: full or empty
        print(f"   variant {name}: {len(Wref)}/1000 controllable, "
              f"{e.iterations} iterations, factored full={fr.full}")


def _restricted_cases():
    """Safe sets that are strict subsets of the grid -> non-trivial fixed points."""
    rng = np.random.default_rng(3)
    grid = np.indices((10, 10, 10))
    yield "random_95", rng.random(1000) < 0.95
    yield "random_80", rng.random(1000) < 0.80
    yield "band", ((grid.sum(0) >= 6) & (grid.sum(0) <= 22)).ravel()
    yield "hole", ~((abs(grid - 5) <= 1).all(0)).ravel()
    yield "room0_cold_forbidden", (grid[0] >= 3).ravel()


def test_general_fixed_point_matches_reference():
    """General path (W smaller than the grid) against the brute-force reference,
    and the witness input really keeps every successor cell inside W."""
    p, N = BASE, 3
    ab = explicit.build_abstraction(p, N)
    joint = list(product(p.inputs, repeat=N))
    nontrivial = 0
    for name, W0 in _restricted_cases():
        e = explicit.synthesize(ab, W0)
        Wref, it = ref_fixed_point(p, N, as_set(W0, p.nd, N))
        Wset = as_set(e.W, p.nd, N)
        assert Wset == Wref and e.iterations == it, name
        for q in Wset:
            box = ref_post(p, q, joint[e.witness[int(np.ravel_multi_index(q, (p.nd,) * N))]])
            assert box is not None and all(c in Wset for c in product(*box)), name
        nontrivial += 0 < len(Wset) < int(W0.sum())
        print(f"   safe subset {name}: |W0|={int(W0.sum())} -> |W*|={len(Wset)} in {it} iterations")
    assert nontrivial >= 2


def test_general_path_n4_consistency():
    """N=4: the returned set is a fixed point and its witness is safe (self-check)."""
    p, N = BASE, 4
    ab = explicit.build_abstraction(p, N)
    W0 = np.random.default_rng(5).random(10 ** N) < 0.85
    e = explicit.synthesize(ab, W0)
    again = explicit.synthesize(ab, e.W)
    assert np.array_equal(again.W, e.W) and again.iterations == 1
    assert ((e.witness >= 0) == e.W).all()
    print(f"   N=4 random 85% safe subset -> {int(e.W.sum())}/10000 in {e.iterations} iterations")


def test_closed_loop_simulation():
    for N in (3, 4, 7, 50, 1000):
        for policy in ("min", "max", "random"):
            for init in ("random", "corners", "cold", "hot"):
                lo, hi = simulate(N, steps=300, policy=policy, init=init, seed=N)
                assert 17 - 1e-9 <= lo and hi <= 22 + 1e-9, (N, policy, init, lo, hi)


def test_exact_closed_loop_small():
    """Exact rational closed loop (no float tolerance) for N=3, adversarial inits."""
    p = BASE
    ctl = SafetyController(p)
    rng = np.random.default_rng(7)
    for trial in range(30):
        T = [F(int(rng.integers(17000, 22001)), 1000) for _ in range(3)]
        if trial < 8:
            T = [F(17) if (trial >> i) & 1 else F(22) for i in range(3)]
        for _ in range(40):
            adm = ctl.admissible(np.array([float(x) for x in T]))
            u = [p.inputs[int(rng.choice(np.flatnonzero(adm[i])))] for i in range(3)]
            T = [T[i] + p.alpha * (T[(i + 1) % 3] + T[i - 1] - 2 * T[i])
                 + p.beta * (p.Te - T[i]) + p.gamma * (p.Th - T[i]) * u[i] for i in range(3)]
            assert all(p.lo <= x <= p.hi for x in T)


def test_constant_input_certificate():
    """Analytic certificate: u = 0.3 everywhere maps [17,22]^N into itself."""
    p, u = BASE, F(3, 10)
    row = p.c(u) + 2 * p.alpha
    assert p.c(u) >= 0 and row * p.lo + p.k(u) >= p.lo and row * p.hi + p.k(u) <= p.hi


if __name__ == "__main__":
    import time
    tests = [(k, v) for k, v in sorted(globals().items()) if k.startswith("test_")]
    for name, fn in tests:
        t0 = time.perf_counter()
        fn()
        print(f"PASS {name}  ({time.perf_counter() - t0:.2f}s)")
    print(f"{len(tests)} tests passed")
