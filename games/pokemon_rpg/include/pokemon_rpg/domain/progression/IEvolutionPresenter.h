#pragma once
#include <functional>

namespace pokemon_rpg
{
class EvolutionService;
struct EvolutionView;

// ---------------------------------------------------------------------------
// IEvolutionPresenter — the port through which ProgressionService shows an
// evolution (docs/06_exp_evo ARCHITECTURE §5.2, §8.2). Declared in domain/,
// implemented in state/ (StateStackPresenter), so progression never includes a
// state or UI header.
//
// showEvolution plays `view`'s evolution with `evolution`: it may call
// setWhite and showForm while it plays, then exactly one of commit or cancel
// for view.entity, then onDone(evolved) exactly once, `evolved` saying which.
// onDone may come later (an animation) or before the call returns.
// ---------------------------------------------------------------------------
class IEvolutionPresenter
{
public:
    using DoneFn = std::function<void(bool evolved)>;

    virtual ~IEvolutionPresenter() = default;

    virtual void showEvolution(EvolutionService &evolution, const EvolutionView &view, DoneFn onDone) = 0;
};

} // namespace pokemon_rpg
