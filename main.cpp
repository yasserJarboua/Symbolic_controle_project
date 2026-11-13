#include "automaton_controller.hpp"

int main(){
// Automaton from §2.2.2 example: states {a=0, b=1, c=2, d=3, e=4}
// Labels: 0=none, 1=Q1, 2=Q2, 3=Q3, 4=Q4
FiniteAutomaton aut;
aut.num_states    = 5;
aut.initial_state = 0; // a
aut.num_labels    = 5;
aut.is_final      = {false, false, false, true, false}; // d=3 is final
aut.delta = {
    // state a: on Q1→b, Q2→c, Q4→e, else→a stays (or →e if spec forbids)
    {0, 1, 2, -1, 4},  // a: label 0→a, 1→b, 2→c, 3→-1(dead), 4→e
    // state b: on Q3→d, Q4→e, else→b
    {1, 1, 1,  3, 4},  // b
    // state c: on Q3→d, Q4→e, else→c
    {2, 2, 2,  3, 4},  // c
    // state d (final): stays
    {3, 3, 3,  3, 3},  // d
    // state e (sink): stays dead
    {4, 4, 4,  4, 4},  // e
};

// Labeling function matching §3.2
auto label_fn = [&](State xi) -> int {
    // check which Qi the cell belongs to, return 1..4 or 0
    // ... (use grid.cellBounds to get the cell's bounding box)
};

auto res = synthesizeAutomaton(abs, aut, label_fn);
// res.initial_winning = Q₀ (starting cells from which spec is satisfiable)
// res.policy[(psi,xi)] = action to apply when in automaton state psi at cell xi
return 0;
}