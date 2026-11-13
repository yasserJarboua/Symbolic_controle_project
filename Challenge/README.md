# Challenge: temperature regulation in a circular building

Symbolic safety-controller synthesis for the N-room ring (slides 14–16 of
`Symbolic_control_project.pdf`), with the fixed model, safe set and granularity
(`nd = 10`, `nu = 3`).

## Result

**The safe set `[17, 22]^N` is certified for every `N >= 3`, with 100 % of the
`10^N` symbolic states controllable, in about 10 microseconds total
(`T_abs + T_ctrl`, C++; 0.4 ms in Python) and under 5 MB, independent of N.**

The maximal (most permissive) safety controller is a 1000-entry table: each
heater chooses from a set of allowed inputs that depends only on its own cell
and its two neighbours' cells.

This is not an approximation. It is the same abstraction and the same
fixed point as the monolithic method, stored in factored form. The explicit
engines in this folder build the monolithic model independently and agree
with it for every N they can reach.

If the monolithic abstraction must be enumerated state by state instead, the
C++ explicit engine does that up to N = 11 (see the benchmark).

## Why the curse of dimensionality does not apply here

Write the dynamics of room i as

    T_i+ = c(u_i) T_i + α (T_{i-1} + T_{i+1}) + k(u_i)
    c(u) = 1 − 2α − β − γu = 0.055, 0.028, 0.001   for u = 0, 0.3, 0.6
    k(u) = β Te + γ Th u  = −0.045, 1.305, 2.655

**1. The abstraction is a product of identical local tables.**
All coefficients are non-negative, so the system is monotone and the reach set
of a cell `[q_lo, q_hi]` under input u is tightly enclosed by the box
`[f(q_lo, u), f(q_hi, u)]`. Component i of that box depends only on
`(q_{i-1}, q_i, q_{i+1}, u_i)`. The set of cells meeting a box is the product
of the per-room cell ranges, so

    Post(q, u) = ∏_i δ(q_{i-1}, q_i, q_{i+1}, u_i)

and by ring symmetry one table δ with `10³ × 3 = 3000` entries is the entire
transition relation of the `10^N`-state, `3^N`-input abstraction, for any N.

**2. The safety fixed point converges at the first iteration.**
Start from `W0 = Q` (all cells). `Post(q, u) ⊆ Q` holds iff every room's
interval stays in `[17, 22]`, and each room has its own input, so

    W1 = { q : mask(q_{i-1}, q_i, q_{i+1}) ≠ ∅ for all i },
    mask(a, b, c) = { u : δ(a, b, c, u) is safe }.

Exhaustive check: `mask` is non-empty for all 1000 triples. Any ring with
`N >= 3` only ever presents triples from this set, hence `W1 = Q = W0`: the
maximal controlled invariant set is the whole grid and the maximal controller
is `C(q) = ∏_i mask(q_{i-1}, q_i, q_{i+1})`. The 1000-triple check is the
certificate, and it does not mention N.

**3. Independent analytic confirmation.**
With `u_i = 0.3` everywhere, `T_i+ = 0.028 T_i + 0.45 (T_{i-1} + T_{i+1}) + 1.305`.
The coefficients are non-negative and sum to 0.928, so `[17, 22]^N` maps into
`[0.928·17 + 1.305, 0.928·22 + 1.305]^N = [17.081, 21.721]^N`. The constant
input 0.3 is always in the mask; the synthesized controller is strictly more
permissive (e.g. it allows heaters off whenever the neighbours are warm
enough).

**Optimality.** Certified N is unbounded and the controllable fraction is
100 %, so neither can be improved. The time is a constant of about 10
microseconds in C++.

## Exact arithmetic

Transitions are decided in integer arithmetic (everything scaled by the common
denominator 1000 in cell units), never in floating point. This matters: for
example `T_i = 19`, `T_{i-1} + T_{i+1} = 40`, `u = 0` gives exactly `19.0`, a
cell boundary. Cells are closed as on the slides, so a bound on a boundary
reaches both adjacent cells (the conservative choice).

## Files

| file | role |
|---|---|
| `challenge.cpp` | C++ implementation of both engines (the competition entry) |
| `model.py` | parameters, exact integer dynamics, local table δ |
| `compositional.py` | factored abstraction + synthesis, Python reference |
| `explicit.py` | monolithic baseline in numpy; general fixed point, also for arbitrary safe subsets of the grid; stores a witness input per state |
| `controller.py` | concrete controller (`min` / `max` / `random` admissible input) and closed-loop simulation |
| `run_competition.py` | Python benchmark; writes `results.md`, `results.json` |
| `test_challenge.py`, `test_cpp.py` | tests of the Python engines; cross-checks of C++ against Python |

    g++ -O3 -march=native -std=c++17 -pthread -static challenge.cpp -o challenge

    challenge factored                 # certificate for every N
    challenge explicit 10              # enumerate all 10^10 states (matrix-free)
    challenge explicit 8 --store       # materialise the transition tables first
    python test_challenge.py           # Python tests (~50 s)
    python test_cpp.py                 # C++ against Python

The Python side needs Python 3 and numpy.

### The C++ explicit engine

- **Matrix-free by default.** Successor boxes are recomputed on demand from the
  integer dynamics; the only large array is the safe set, one bit per state.
  `T_abs` and `T_ctrl` are then a single fused pass, reported as `T_ctrl`.
- **`--store`** materialises the transition tables first (3N bytes per state),
  so `T_abs` and `T_ctrl` are measured separately. Memory limits this to N = 8.
- **Incremental sweep.** States are visited in odometer order; moving to the
  next state changes the last digit, so only three rooms' successors are
  recomputed, not N.
- **Parallel, in place.** Threads apply the safety operator directly on the
  shared atomic bitset. Removals in any order converge to the same greatest
  fixed point, so no second copy of the set is needed.
- It handles the general case too (`--w0 FILE` restricts the safe set), where
  it enumerates joint inputs and checks every cell of the successor box.

## Benchmark

Windows 11, 14 logical cores, 31 GB RAM, g++ 15.2 `-O3 -march=native`.
Peak memory is the peak resident set of the process.

**Factored engine (any N):**

| implementation | T_abs | T_ctrl | total | iterations | peak memory | controllable |
|---|---|---|---|---|---|---|
| C++ | 7 µs | 2.5 µs | ~10 µs | 1 | 4.5 MB | 100 % |
| Python | 0.32 ms | 0.04 ms | 0.36 ms | 1 | 30 MB | 100 % |

Timings are medians (2001 runs in C++, 21 in Python). The Python engine was
run for N from 3 to 10^6 with the same timings; see `results.md`.

**Explicit engine, C++, 14 threads, matrix-free:**

| N | symbolic states | total time | passes | peak memory | controllable |
|---|---|---|---|---|---|
| 3 | 10^3 | 1.9 ms | 1 | 5 MB | 100 % |
| 4 | 10^4 | 3.0 ms | 1 | 5 MB | 100 % |
| 5 | 10^5 | 7.4 ms | 1 | 5 MB | 100 % |
| 6 | 10^6 | 17 ms | 1 | 5 MB | 100 % |
| 7 | 10^7 | 65 ms | 1 | 6 MB | 100 % |
| 8 | 10^8 | 0.51 s | 1 | 17 MB | 100 % |
| 9 | 10^9 | 3.8 s | 1 | 124 MB | 100 % |
| 10 | 10^10 | 41 s | 1 | 1197 MB | 100 % |
| 11 | 10^11 | 476 s | 1 | 11926 MB | 100 % |

On one thread N = 8 takes 3.8 s, so 14 threads give about 7×.

**Explicit engine with stored transition tables (`--store`), C++ against Python:**

| N | C++ T_abs | C++ T_ctrl | C++ memory | Python T_abs | Python T_ctrl | Python memory |
|---|---|---|---|---|---|---|
| 3 | 2.2 ms | 3.2 ms | 5 MB | 1.6 ms | 0.24 ms | 30 MB |
| 4 | 2.4 ms | 1.7 ms | 5 MB | 7.1 ms | 1.4 ms | 33 MB |
| 5 | 8.7 ms | 2.3 ms | 6 MB | 143 ms | 10 ms | 67 MB |
| 6 | 31 ms | 4.8 ms | 22 MB | 1.66 s | 113 ms | 476 MB |
| 7 | 0.18 s | 19 ms | 206 MB | 19.6 s | 1.38 s | 1365 MB |
| 8 | 2.1 s | 0.11 s | 2306 MB | not run | not run | about 5 GB |

Python is single-threaded. At N = 3 and 4 the C++ times are dominated by
starting 14 threads.

Closed-loop simulations of the concrete system (Python; random, coldest,
hottest and mixed-corner initial states; least-heating, most-heating and
random admissible policies) stay inside `[17, 22]` for every N tried, up to
one million rooms.

## Tests

`test_challenge.py` (11 tests, all passing):

- local table against an independent `Fraction` implementation of the slide formula;
- the exact boundary case above;
- corner images bound random points of each cell (monotonicity);
- factored controller equals the explicit engine's controller, state by state, for N = 3, 4, 5;
- N = 3 against a brute-force fixed point that enumerates all 27 joint inputs and every successor cell;
- general fixed-point path against that brute force on five restricted safe sets (e.g. 788 safe cells → 341 controllable in 10 iterations), including a check that the stored witness input is safe;
- parameter variants (no 0.3 input, `Te = −30`, `Th = 30`, weak inputs);
- closed-loop simulation for N = 3 … 1000, and an exact rational closed loop for N = 3;
- the analytic certificate of point 3.

`test_cpp.py` (3 tests, all passing):

- the C++ factored mask table is identical to the Python one;
- the C++ explicit engine returns the full grid for N = 3 … 6 in matrix-free, stored and single-thread modes;
- on restricted safe sets (N = 3, 4, 5) its fixed point equals the Python one bit for bit, in all three modes.

## Complexity

| | factored | explicit, matrix-free (C++) | explicit, stored |
|---|---|---|---|
| time, this instance | `O(nd³ · nu)` | `O(nd^N)` amortised (three rooms per state) | `O(nd^N · N · nu)` |
| time per pass, general case | not applicable | `O(nd^N · nu^N · 2^N · N)` worst case | same |
| memory | `O(nd³ · nu)` | `nd^N / 8` bytes | `3N · nd^N` bytes |
| controller lookup, per step | `O(N)` | `O(N)` | `O(N)` |

## Limitations

- The factored engine proves the result only when no neighbour triple is
  blocked, which is the case for the competition instance. For other
  parameters or safe sets where the first pass removes states, the fixed
  point is no longer a product; the engine reports `full = false` and the
  explicit engine must be used. Its general path is exponential in N per
  state (all joint inputs, all box cells) and is practical only for small N;
  a BDD/MDD fixed point over the factored relation would be the next step.
- The explicit C++ engine is limited by the bitset: N = 11 needs about 12 GB,
  N = 12 would need 125 GB.
- The C++ engine does not store a witness input per state in the general
  case (the Python one does). On the competition instance the controller is
  the local mask table, which `challenge factored --export FILE` writes.
- The guarantee is for the model as given: no disturbance term, exact cell
  measurement of each room and its two neighbours.
- "Abstraction time" for the factored engine is the time to build δ. If the
  competition requires the monolithic transition relation to be materialised,
  the `--store` rows are the relevant ones (N = 8); if enumerating every state
  is enough, the matrix-free rows are.
