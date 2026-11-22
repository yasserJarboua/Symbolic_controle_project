# Challenge: temperature regulation in a circular building

Symbolic safety controller for the N-room ring (project slides 14–16), written
in C++17 in the style of the `Task/` project: plain structs and free functions,
cell `0` = `HORS`, and grid cells numbered from 1.

## Result

`[17, 22]^N` is certified safe for **every N ≥ 3**, with **100 %** of the `10^N`
symbolic states controllable, after **1 iteration** of Algorithm 1. Synthesis
takes **about 10 µs** and about 5 MB of memory, whatever N is.

## The method in short

Room i's next temperature depends only on `(T_{i−1}, T_i, T_{i+1}, u_i)`, and
every coefficient is ≥ 0, so the system is monotone. As a result:

1. **Abstraction.** A local table `delta[a][b][c][k]` (10 × 10 × 10 × 3 entries)
   gives the successor cells of one room. It is computed from the lowest and
   highest corners of the cell triple, in exact integer arithmetic. The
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

## Files

| File | Contents |
|---|---|
| `ring_model.hpp` | `RingParams` (constants + exact integer coefficients), `roomNextCellUnits`, `isMonotone` |
| `ring_grid.hpp` | `RoomGrid`, `RingGrid` (encode/decode of states), `RoomInputs`, `RingInputs` (decode of joint inputs) |
| `local_table.hpp/.cpp` | `LocalEntry`, `LocalTable`, `buildLocalTable`: the factored abstraction |
| `factored_controller.hpp/.cpp` | `FactoredSafetyResult`, `synthesizeFactoredSafety`, `controllableFraction` (transfer matrix), `exportController` |
| `ring_abstraction.hpp` | `RingAbstraction`: explicit tables with the same interface as Task's `BoxAbstraction` (N ≤ 5) |
| `explicit_controller.hpp/.cpp` | Task's Algorithm 1 (`controllablePredecessor`, `synthesizeSafety`) for `RingAbstraction`, reusing `Task/controller.hpp` types |
| `matrix_free.hpp/.cpp` | `BitStateSet`, `synthesizeSafetyMatrixFree`: monolithic fixed point over all 10^N states with one bit per state and no stored transitions (N ≤ 11) |
| `metrics.hpp` | `Timer`, `peakMemoryMB`, `CompetitionRow`, `printReport` |
| `main.cpp` | Command line |
| `build.bat` | Builds `challenge.exe` |

## Build

On Windows with MSYS2 (`C:\msys64\ucrt64\bin\g++.exe`), run:

```bat
build.bat
```

Or with g++ directly, from this folder:

```sh
g++ -std=c++17 -O3 -march=native -fopenmp -static -I. local_table.cpp factored_controller.cpp explicit_controller.cpp matrix_free.cpp main.cpp -o challenge.exe
```

`-fopenmp` parallelises the explicit and matrix-free engines; leaving it out gives
a sequential build. `-static` makes the executable run outside the MSYS2 shell.

## Running with different N

There are three engines. All of them compute the same symbolic model and the same R*.

| Engine | Command | Valid N | Use |
|---|---|---|---|
| factored | `challenge factored 3 4 5 10 100 1000` | any N ≥ 3 | Competition entry: largest N, fastest |
| explicit | `challenge explicit 4` | 3 – 5 | Task's Algorithm 1 on stored tables, as in the course |
| matrix-free | `challenge matrixfree 9 [threads]` | 3 – 11 | Enumerates every one of the 10^N states |

Other commands:

```sh
challenge factored                      # default list N = 3..10, 20, 50, 100, 1000
challenge table controller.txt          # print the local table, export the controller
challenge report 9                      # full table: factored + explicit + matrix-free up to N=9
```

Every command prints the quantities slide 16 asks for: `T_abs`, `T_ctrl`,
iterations, peak memory and the percentage of controllable states.

### Memory and time limits per engine

- **explicit:** tables take `10^N · 3^N · (2N+1)` bytes. About 375 MB at N = 5; N = 6 would need about 9 GB.
- **matrix-free:** one bit per state, `10^N / 8` bytes: 125 MB at N = 9, 1.25 GB at N = 10, 12.5 GB at N = 11.
- **factored:** constant (3000-entry table). Counting with the transfer matrix costs `O(100³ log N)`.

## Measured results

Windows 11, g++ 15 `-O3 -fopenmp`, all threads. Peak memory is for the whole process.

| engine | N | T_abs | T_ctrl | iterations | peak memory | controllable |
|---|---|---|---|---|---|---|
| factored | 3 … 100 000 | ~9 µs | ~2 µs | 1 | 5.4 MB | 100 % |
| explicit | 4 | 8.7 ms | 140 ms | 1 | 19 MB | 100 % |
| explicit | 5 | 337 ms | 8.8 s | 1 | 376 MB | 100 % |
| matrix-free | 6 | 11 µs | 13 ms | 1 | 5 MB | 100 % |
| matrix-free | 7 | 15 µs | 99 ms | 1 | 6 MB | 100 % |
| matrix-free | 8 | 10 µs | 1.05 s | 1 | 17 MB | 100 % |
| matrix-free | 9 | 10 µs | 12.3 s | 1 | 124 MB | 100 % |

## Limits

- The factored engine is exact when no triple has an empty mask, which is the
  case for the competition instance. Otherwise it prints a warning, and
  `matrixfree` (general path) gives the exact R*.
- The guarantee holds for the model as given on the slides: no disturbance term,
  and each heater reads the cells of its own room and its two neighbours.
- Ask your instructor whether a factored certificate counts as a "certified N".
  If not, the matrix-free rows (up to N = 10 or 11, depending on RAM) are the
  monolithic answer.

Reference: A. Girard, P.-J. Meyer, A. Saoud, *Approches symboliques pour le
contrôle des systèmes non linéaires*, Techniques de l'Ingénieur S7467 (2024):
Equation (8), Algorithm 1, Theorems 1–2, §1.1.3 (monotone systems).
