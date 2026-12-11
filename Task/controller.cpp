
#include "controller.hpp"
#include "transition.hpp"
#include <stdexcept>

PredecessorResult controllablePredecessor(const BoxAbstraction& abs,const StateSet& target,const StateSet& domain){
    if (abs.LO.empty())
        throw std::invalid_argument(
            "controllablePredecessor: abstraction not built (call build() first)");

    PredecessorResult result;
    std::vector<int> succs;

    for (State const& s : domain){
        if (s <= 0 || s > abs.nCells)
            continue;

        std::vector<Action> winning;

        for (int u = 0; u < abs.nU; ++u) {
            abs.successeurs(s, u, succs);

            if (succs.empty())
                continue;

            bool allInTarget = true;
            for (int succ:succs){
                if (succ == (int) Grid::HORS || target.find((State)succ)==target.end()){
                    allInTarget=false;
                    break;
                }
            }

            if (allInTarget) {
                winning.push_back(u);
            }
        }

        if (!winning.empty()) {
            result.states.insert(s);
            result.allowedActions[s] = std::move(winning);
        }
    }

    return result;
}

SafetyResult synthesizeSafety(const BoxAbstraction& abs,
                              const StateSet& safe)
{
    if (abs.LO.empty())
        throw std::invalid_argument(
            "synthesizeSafety: abstraction not built (call build() first)");

    SafetyResult result;
    result.iterations = 0;

    StateSet current;
    for (State s : safe) {
        if (s > 0 && s <= abs.nCells)
            current.insert(s);
    }

    while(true){

        result.iterations++;
        PredecessorResult pre = controllablePredecessor(abs, current, current);
        StateSet next;
        for (State s : pre.states) {
            if (safe.count(s))
                next.insert(s);
        }

        if (next.size() == current.size() && next == current) {
            result.winningSet = std::move(current);
            result.allowedActions = std::move(pre.allowedActions);
            break;
        }

        current = std::move(next);
    }

    return result;
}

ReachabilityResult synthesizeReachability(const BoxAbstraction& abs,
                                         const StateSet& goal,
                                         const StateSet& domain)
{
    if (abs.LO.empty())
        throw std::invalid_argument(
            "synthesizeReachability: abstraction not built (call build() first)");

    ReachabilityResult result;
    result.iterations = 0;

    StateSet current;
    for (State s : goal) {
        if (s > 0 && s <= abs.nCells && domain.count(s))
            current.insert(s);
    }

    for (State s : current) {
        result.rank[s] = 0;
    }
    while(true){
        result.iterations++;
        PredecessorResult pre = controllablePredecessor(abs, current, domain);

        StateSet next = current;
        StateSet newStates;

        for (State s : pre.states) {
            if (current.find(s) == current.end()) {
                next.insert(s);
                newStates.insert(s);
            }
        }

        for (State s : newStates) {
            result.rank[s] = result.iterations;

            const auto& actions = pre.allowedActions.at(s);
            result.policy[s] = actions.front();
        }
        if (next.size() == current.size()){
            result.winningSet = std::move(next);
            break;
        }
        current = std::move(next);
    }
    return result;
}
