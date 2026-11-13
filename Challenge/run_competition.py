"""Competition benchmark: T_abs, T_ctrl, peak memory, % controllable states.

    python run_competition.py                 # default sweep
    python run_competition.py --explicit-max 7 --factored 3 4 5 10 100 1000000

Each measurement runs in a fresh process so that peak memory (peak resident
set of that process, interpreter and numpy included) is not polluted by other
runs.  Results are printed and written to results.json / results.md.
"""
from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))


def peak_rss_mb() -> float:
    if os.name == "nt":
        import ctypes
        import ctypes.wintypes as wt

        class PMC(ctypes.Structure):
            _fields_ = [("cb", wt.DWORD), ("PageFaultCount", wt.DWORD)] + [
                (n, ctypes.c_size_t) for n in (
                    "PeakWorkingSetSize", "WorkingSetSize", "QuotaPeakPagedPoolUsage",
                    "QuotaPagedPoolUsage", "QuotaPeakNonPagedPoolUsage",
                    "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage")]

        k32, psapi = ctypes.windll.kernel32, ctypes.windll.psapi
        k32.GetCurrentProcess.restype = wt.HANDLE
        psapi.GetProcessMemoryInfo.argtypes = [wt.HANDLE, ctypes.POINTER(PMC), wt.DWORD]
        pmc = PMC()
        pmc.cb = ctypes.sizeof(PMC)
        psapi.GetProcessMemoryInfo(k32.GetCurrentProcess(), ctypes.byref(pmc), pmc.cb)
        return pmc.PeakWorkingSetSize / 2 ** 20
    import resource
    r = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    return r / 2 ** 20 if sys.platform == "darwin" else r / 1024


def worker(engine: str, N: int) -> dict:
    import numpy as np  # noqa: F401  (imported before the baseline is taken)
    from model import Params
    base = peak_rss_mb()
    p = Params()
    if engine == "explicit":
        import explicit
        ab = explicit.build_abstraction(p, N)
        r = explicit.synthesize(ab)
        out = dict(t_abs=ab.t_abs, t_ctrl=r.t_ctrl, iterations=r.iterations,
                   controllable_pct=r.controllable_percent,
                   controllable_states=str(int(r.W.sum())))
    elif engine == "factored":
        import compositional
        runs = [compositional.synthesize(p) for _ in range(21)]
        r = runs[0]
        med = lambda xs: sorted(xs)[len(xs) // 2]
        out = dict(t_abs=med([x.t_abs for x in runs]), t_ctrl=med([x.t_ctrl for x in runs]),
                   iterations=r.iterations, controllable_pct=r.controllable_percent(N),
                   controllable_states=f"10^{N}")
        out["peak_mb"] = peak_rss_mb()       # before the (optional) simulation below
        # concrete closed-loop evidence at this N (not part of the timings)
        if N <= 2_000_000:
            from controller import simulate
            t0 = time.perf_counter()
            lo = hi = None
            for policy, init in (("random", "random"), ("min", "corners"), ("max", "cold")):
                a, b = simulate(N, steps=100, policy=policy, init=init, seed=N % 9973)
                lo, hi = (a if lo is None else min(lo, a)), (b if hi is None else max(hi, b))
            out.update(sim_min=lo, sim_max=hi, sim_time=time.perf_counter() - t0)
    else:
        raise ValueError(engine)
    out.setdefault("peak_mb", peak_rss_mb())
    out.update(engine=engine, N=N, baseline_mb=base)
    return out


def run(engine: str, N: int) -> dict:
    cp = subprocess.run([sys.executable, os.path.abspath(__file__), "--worker", engine, str(N)],
                        capture_output=True, text=True, cwd=HERE)
    if cp.returncode != 0:
        return dict(engine=engine, N=N, error=cp.stderr.strip().splitlines()[-1] if cp.stderr else "failed")
    return json.loads(cp.stdout.strip().splitlines()[-1])


def fmt_t(s: float) -> str:
    return f"{s*1e6:.0f} us" if s < 1e-3 else f"{s*1e3:.1f} ms" if s < 1 else f"{s:.2f} s"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--worker", nargs=2)
    ap.add_argument("--explicit-max", type=int, default=7)
    ap.add_argument("--factored", type=int, nargs="*",
                    default=[3, 4, 5, 6, 7, 8, 10, 20, 100, 10_000, 1_000_000])
    a = ap.parse_args()
    if a.worker:
        print(json.dumps(worker(a.worker[0], int(a.worker[1]))))
        return

    rows = []
    for N in range(3, a.explicit_max + 1):
        rows.append(run("explicit", N))
        print(rows[-1], flush=True)
    for N in a.factored:
        rows.append(run("factored", N))
        print(rows[-1], flush=True)

    lines = ["| engine | N | symbolic states | T_abs | T_ctrl | T_abs + T_ctrl | iterations | "
             "peak memory (process) | controllable | closed-loop range (sim) |",
             "|---|---|---|---|---|---|---|---|---|---|"]
    for r in rows:
        if "error" in r:
            lines.append(f"| {r['engine']} | {r['N']} | 10^{r['N']} | error: {r['error']} |||||||")
            continue
        sim = f"[{r['sim_min']:.3f}, {r['sim_max']:.3f}]" if "sim_min" in r else "-"
        lines.append(
            f"| {r['engine']} | {r['N']} | 10^{r['N']} | {fmt_t(r['t_abs'])} | {fmt_t(r['t_ctrl'])} | "
            f"{fmt_t(r['t_abs'] + r['t_ctrl'])} | {r['iterations']} | "
            f"{r['peak_mb']:.0f} MB (interpreter baseline {r['baseline_mb']:.0f} MB) | "
            f"{r['controllable_pct']:.0f} % | {sim} |")
    table = "\n".join(lines)
    print("\n" + table)
    with open(os.path.join(HERE, "results.json"), "w", encoding="utf-8") as f:
        json.dump(rows, f, indent=1)
    with open(os.path.join(HERE, "results.md"), "w", encoding="utf-8") as f:
        f.write(table + "\n")


if __name__ == "__main__":
    main()
