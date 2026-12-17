#pragma once
#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// EvolutionAnimation — the evolution screen's timeline, without input or a
// state stack (docs/06_exp_evo ARCHITECTURE §9, E09). It plays
// EvolutionTimeline through a Driver: the sprite fades to white on the old
// form, the forms swap, it holds and fades back on the new form, then commit
// once. A cancel before the commit (D70 Q3) shows the old form and fades the
// white from where it is to 0 over config.fadeOut, then cancels instead.
// EvolutionState drives it with EvolutionService; tests with a fake.
// ---------------------------------------------------------------------------
class EvolutionAnimation
{
public:
    // What the animation changes. EvolutionState forwards to EvolutionService
    // for one entity.
    class Driver
    {
    public:
        virtual ~Driver() = default;
        virtual void setWhite(float white) = 0;
        virtual void showForm(bool evolved) = 0;
        virtual bool commit() = 0; // whether it evolved
        virtual void cancel() = 0;
    };

    // `driver` must outlive the animation (EvolutionState owns both).
    EvolutionAnimation(const EvolutionConfig &config, Driver &driver) : config_(config), driver_(driver) {}

    // Shows the old form (its first frame, facing down) at white 0.
    void start();
    // Advances by `dt` seconds. Nothing once finished.
    void update(float dt);
    // Asks to stop the evolution. Ignored once finished or already cancelling.
    void requestCancel();

    bool finished() const { return finished_; }
    // Whether it ended with a commit that evolved (false while it runs).
    bool evolved() const { return evolved_; }
    bool cancelling() const { return cancelling_; }

private:
    void white(float value);

    EvolutionConfig config_; // a copy: the animation doesn't depend on GameConfig's lifetime
    Driver &driver_;         // owned by the same EvolutionState, declared before it
    float t_ = 0.f;
    float white_ = 0.f;
    bool shownEvolved_ = false;
    bool cancelling_ = false;
    float cancelT_ = 0.f;
    float cancelFrom_ = 0.f;
    bool finished_ = false;
    bool evolved_ = false;
};

} // namespace pokemon_rpg
