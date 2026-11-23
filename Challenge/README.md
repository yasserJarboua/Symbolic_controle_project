# Challenge: temperature regulation in a circular building

Symbolic safety controller for the N-room ring (project slides 14–16), written
in C++17 with plain structs and free functions. Cell `0` = `HORS` (outside the
safe set) and grid cells are numbered from 1.

The cells are **disjoint** and form a partition of [17, 22]:
`cell k = [17 + 0.5(k−1), 17 + 0.5k[` for k = 1..9, and `cell 10 = [21.5, 22]`
(closed, so that 22 °C belongs to a cell). Every temperature has exactly one
cell, given by `cellOfTemperature` in `ring_model.hpp`.

## Result

`[17, 22]^N` is certified safe for **every N ≥ 3**, with **100 %** of the `10^N`
symbolic states controllable, after **1 iteration** of Algorithm 1. Synthesis
takes **about 30 µs** (abstraction + synthesis) and about 5 MB of memory, whatever N is (N is a 64-bit
unsigned integer: tested up to N = 18,446,744,073,709,551,615 = 2^64 − 1).

## The method in short

Room i's next temperature depends only on `(T_{i−1}, T_i, T_{i+1}, u_i)`, and
every coefficient is ≥ 0, so the system is monotone. As a result:

1. **Abstraction.** A local table `delta[a][b][c][k]` (10 × 10 × 10 × 3 entries)
   gives the successor cells of one room. It is computed from the lowest and
   highest corners of the cell triple, in exact integer arithmetic. Because the
   cells are half-open, the highest corner is not reached: the reachable set is
   `[zlo, zhi[`, and a bound lying exactly on a boundary touches only one cell. The
   transition function of the full model is the product of these local ranges:
   `g(ξ, σ) = Π_i delta[ξ_{i−1}][ξ_i][ξ_{i+1}][σ_i]`, or `HORS` if a room leaves
   [17, 22].
2. **Synthesis.** For a product target set, Pre splits room by room:
   `∃σ ∀i ⇔ ∀i ∃σ_i`. Starting from `R_0 = Q_s`, each triple gets its allowed
   inputs, `mask(a,b,c) = {k : delta[a][b][c][k] is not OUT}`. No mask is empty,
   so `Pre(R_0) = R_0`: the fixed point is reached in 1 iteration, for every N.
3. **Controller (Theorem 2).** `H(ξ) = Π_i mask(ξ_{i−1}, ξ_i, ξ_{i+1})`. It is
   decentralised: heater i only needs the cells of rooms i−1, i and i+1.
   The constant input u = 0.3 is always allowed, since it maps [17, 22]^N into
   [17.08, 21.72]^N.
4. **Counting.** The percentage of controllable states is `trace(M^N) / 10^N`
   for a 100 × 100 transfer matrix M on pairs of cells (exact for any N).

## Files

| File | Contents |
|---|---|
| `ring_model.hpp` | `RingParams` (constants + exact integer coefficients), `roomNextCellUnits`, `isMonotone`, `cellOfTemperature` (quantizer) |
| `local_table.hpp/.cpp` | `LocalEntry`, `LocalTable`, `buildLocalTable`: the abstraction |
| `safety_controller.hpp/.cpp` | `SafetyResult`, `synthesizeSafety`, `controllableFraction` (transfer matrix), `exportController` |
| `metrics.hpp` | `Timer`, `medianSeconds`, `peakMemoryMB`, `CompetitionRow`, `printReport` |
| `main.cpp` | Command line |
| `build.bat` | Builds `challenge.exe` |

## Build

On Windows with MSYS2 (`C:\msys64\ucrt64\bin\g++.exe`), run:

```bat
build.bat
```

Or with g++ directly, from this folder (with `C:\msys64\ucrt64\bin` on PATH):

```sh
g++ -std=c++17 -O3 -march=native -static -I. local_table.cpp safety_controller.cpp main.cpp -o challenge.exe
```

`-static` makes the executable run outside the MSYS2 shell.

## Running with different N

```sh
challenge run 3 4 5 10 100 1000         # any N >= 3
challenge run                           # default list N = 3..10, 20, 50, 100, 1000
challenge table controller.txt          # print the local table, export the controller
```

`run` prints, for every N, the quantities slide 16 asks for: `T_abs`,
`T_ctrl`, iterations, peak memory and the percentage of controllable states.

## Measured results

Windows 11, g++ 15 `-O3`. Peak memory is for the whole process.

| N | T_abs | T_ctrl | iterations | peak memory | controllable |
|---|---|---|---|---|---|
| 3 … 18,446,744,073,709,551,615 | ~20–40 µs | ~4–7 µs | 1 | 5.4 MB | 100 % |

Timings vary from run to run with machine load; they do not depend on N.

## Limits

- The method is exact when no triple has an empty mask, which is the
  case for the competition instance. Otherwise it prints a warning, and a
  monolithic synthesis over all 10^N states would be needed.
- The guarantee holds for the model as given on the slides: no disturbance term,
  and each heater reads the cells of its own room and its two neighbours.
- Ask your instructor whether this room-by-room certificate counts as a "certified N".

Reference: A. Girard, P.-J. Meyer, A. Saoud, *Approches symboliques pour le
contrôle des systèmes non linéaires*, Techniques de l'Ingénieur S7467 (2024):
Equation (8), Algorithm 1, Theorems 1–2, §1.1.3 (monotone systems).
