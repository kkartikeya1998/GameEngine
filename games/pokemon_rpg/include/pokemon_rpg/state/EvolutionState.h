#pragma once
#include <functional>
#include <memory>

#include "engine/input/ICommand.h"
#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "engine/utility/LifetimeToken.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/state/EvolutionAnimation.h"
#include "pokemon_rpg/state/UiContext.h"

namespace pokemon_rpg
{
struct EvolutionConfig;

// One frame of requests on the evolution screen.
struct EvolutionIntent
{
    bool cancel = false;
};

// Stops the evolution (D70 Q3). Bound to Escape and C by default.
class CancelEvolutionCommand : public engine::ICommand<EvolutionIntent>
{
public:
    void execute(EvolutionIntent &intent) const override { intent.cancel = true; }
};

// ---------------------------------------------------------------------------
// EvolutionState — the evolution screen (docs/06_exp_evo ARCHITECTURE §9, E09):
// an overlay that freezes the world and lets it render, while an
// EvolutionAnimation turns the creature white, swaps its forms faster and
// faster and fades it back in evolved, then commits. A cancel press before the
// commit fades back to the old form instead. When the animation ends it pops
// itself and calls onDone(evolved) once. It consumes Escape, so the pause menu
// doesn't open.
//
// It holds the session's EvolutionService (overlays get services, never the
// Registry): the session outlives it, as it blocks GameplayState, and every
// call first checks the service's token, so a destroyed session is never
// reached (the evolution then ends as cancelled, without touching anything).
// ---------------------------------------------------------------------------
class EvolutionState : public engine::IGameState
{
public:
    using DoneFn = std::function<void(bool evolved)>;

    // `timing` is copied.
    EvolutionState(UiContext ui, const EvolutionConfig &timing, EvolutionService &evolution, EvolutionView view,
                   DoneFn onDone);

    void onEnter() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &, const engine::FrameTime &) override {}
    bool blocksRenderBelow() const override { return false; }

    // Escape and C: CancelEvolutionCommand, Press. Rebinding = bind() on the result.
    static engine::KeyBindings<EvolutionIntent> defaultBindings();

    // What a cancel press does (tests call it directly, as the key would).
    void cancel() { animation_.requestCancel(); }
    // Advances the animation by `dt` seconds and ends the state when it is
    // done. update polls the keys, then calls this with the frame's dt.
    void advance(float dt);

    const EvolutionAnimation &animation() const { return animation_; }

private:
    // Forwards the animation's calls to the service for view_.entity, while
    // the service exists.
    class ServiceDriver final : public EvolutionAnimation::Driver
    {
    public:
        ServiceDriver(EvolutionService &evolution, engine::EntityID entity)
            : evolution_(evolution), token_(evolution.token()), entity_(entity)
        {
        }
        void setWhite(float white) override;
        void showForm(bool evolved) override;
        bool commit() override;
        void cancel() override;

    private:
        // The session's; used only while token_ hasn't expired.
        EvolutionService &evolution_;
        engine::LifetimeToken::Watch token_;
        engine::EntityID entity_;
    };

    UiContext ui_;
    engine::KeyBindings<EvolutionIntent> bindings_;
    ServiceDriver driver_;          // before animation_, which holds a reference to it
    EvolutionAnimation animation_;
    DoneFn onDone_;
    bool done_ = false;
};

} // namespace pokemon_rpg
