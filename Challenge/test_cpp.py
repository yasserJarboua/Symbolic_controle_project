"""Cross-checks of the C++ port against the Python engines.  Run: python test_cpp.py"""
import json
import os
import subprocess
import tempfile

import numpy as np

import compositional
import explicit
from model import Params

HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(HERE, "challenge.exe" if os.name == "nt" else "challenge")


def run(*args):
    out = subprocess.run([EXE, *map(str, args)], capture_output=True, text=True, check=True).stdout
    return json.loads(out.strip().splitlines()[-1])


def test_factored_mask_identical():
    with tempfile.TemporaryDirectory() as tmp:
        f = os.path.join(tmp, "mask.bin")
        r = run("factored", "--export", f)
        mask = np.fromfile(f, dtype=np.uint8).reshape(10, 10, 10)
    assert r["full"] and r["blocked_triples"] == 0
    assert np.array_equal(mask, compositional.synthesize(Params()).mask)


def test_explicit_baseline_full():
    for N in (3, 4, 5, 6):
        for extra in ((), ("--store",), ("--threads", 1)):
            r = run("explicit", N, *extra)
            assert r["controllable_states"] == 10 ** N and r["passes"] == 1, (N, extra)


def test_explicit_general_matches_python():
    """Restricted safe sets: identical fixed point, bit for bit (N = 3, 4, 5)."""
    p = Params()
    rng = np.random.default_rng(11)
    with tempfile.TemporaryDirectory() as tmp:
        for N, density in ((3, 0.80), (3, 0.90), (4, 0.85), (4, 0.93), (5, 0.9)):
            S = 10 ** N
            W0 = rng.random(S) < density
            w0f, outf = os.path.join(tmp, "w0.bin"), os.path.join(tmp, "w.bin")
            np.packbits(W0, bitorder="little").tofile(w0f)
            ref = explicit.synthesize(explicit.build_abstraction(p, N), W0).W
            for extra in ((), ("--store",), ("--threads", 1)):
                r = run("explicit", N, "--w0", w0f, "--dump", outf, *extra)
                W = np.unpackbits(np.fromfile(outf, dtype=np.uint8), bitorder="little")[:S].astype(bool)
                assert np.array_equal(W, ref), (N, density, extra)
                assert r["controllable_states"] == int(ref.sum())
            print(f"   N={N} density={density}: |W0|={int(W0.sum())} -> |W*|={int(ref.sum())}")


if __name__ == "__main__":
    for name, fn in sorted((k, v) for k, v in globals().items() if k.startswith("test_")):
        fn()
        print("PASS", name)
