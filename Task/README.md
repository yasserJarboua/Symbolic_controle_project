# Symbolic_controle_project

The controller uses the existing `Grid`, `Inputs`, and `BoxAbstraction` structs.
`controller.hpp` declares plain data structs and free functions; `controller.cpp`
implements the algorithms. There is no controller class, constructor, or member
function.

Build the abstraction before calling the synthesis functions:

```cpp
#include "controller.hpp"

Grid grid;
Inputs inputs;
BoxAbstraction abstraction(grid, inputs);
abstraction.build();

// Populate these sets with grid cell indices for your specification.
StateSet safe;
StateSet goal;
StateSet domain;

PredecessorResult predecessor = controllablePredecessor(abstraction, goal, domain);
SafetyResult safety = synthesizeSafety(abstraction, safe);
ReachabilityResult reachability = synthesizeReachability(abstraction, goal, domain);
```

`State` is a 64-bit grid cell index, as returned by `grid.cellIndex(x)`. `Action`
is an input index from zero to `inputs.numInputs - 1`; use
`inputs.concretisation(action)` to obtain the physical command. Populate `safe`
and `goal` with the cells wholly contained in the corresponding physical
regions. Populate `domain` with the cells in which reachability is permitted;
include every cell from zero to `grid.numCells - 1` for unrestricted reachability.

The shared controllable predecessor operator is:

```text
Pre(target) = { state | there exists an action with a nonempty successor set
                       and every successor belongs to target }
```

`controllablePredecessor` restricts these states to `domain` and returns them in
`PredecessorResult.states`, with every witnessing action in `allowedActions`.
Disabled actions and actions with an outside-grid successor cannot win.

Both synthesis algorithms call this operator:

```text
Safety:        R_0 = safe
               R_(k+1) = safe intersect Pre(R_k)

Reachability:  R_0 = goal intersect domain
               R_(k+1) = R_k union (domain intersect Pre(R_k))
```

Each iteration uses the previous set and stops when the set no longer changes.
Safety returns the maximal winning subset and every action preserving it.
Reachability returns one action for each winning non-goal state. Its successors
all belong to the previous layer, so their ranks are strictly smaller. Rank `k`
guarantees reaching the goal in at most `k` transitions. Goal states have rank
zero and no policy entry; reaching the goal completes the objective, without a
requirement to stay there afterward. Restricting `domain` requires staying within
it until the goal is reached.

`grid.hors` is always losing. Indices outside the grid are ignored in specification
sets. Keep the grid, inputs, and abstraction alive and unchanged during each
function call. Synthesis reads the compact abstraction tables without copying
them or constructing a separate transition map. Results contain indices and own
their data. An unbuilt abstraction or mismatched dimensions raises
`std::invalid_argument`.

The implementation follows the first 20 PDF pages of *Approches symboliques pour
le contrôle des systèmes non linéaires*, Antoine Girard, Pierre-Jean Meyer and
Adnane Saoud, Techniques de l'Ingénieur, S7467 v1 (2024):
[publisher reference](https://www.techniques-ingenieur.fr/base-documentaire/automatique-robotique-th16/ingenierie-systeme-42717210/approches-symboliques-pour-le-controle-des-systemes-non-lineaires-s7467/).

| Implementation | Paper reference | PDF page | Printed page |
| --- | --- | --- | --- |
| Controllable predecessor | Equation (8) | 8 | 7 |
| Safety fixed point | Algorithm 1 | 8 | 7 |
| Permitted safety actions | Theorem 2 | 9 | 8 |
| Reachability fixed point and policy | Algorithm 2, Theorem 4 | 10 | 9 |

The domain restriction is an extension of Algorithm 2; using all grid cells
recovers the paper's unrestricted reachability computation.

Build and run the tests with a C++17 compiler:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Wno-unknown-pragmas -I. controller.cpp tests/controller_test.cpp -o controller_test
./controller_test
```

Add `-fopenmp` to parallelize abstraction construction if your compiler supports it.
