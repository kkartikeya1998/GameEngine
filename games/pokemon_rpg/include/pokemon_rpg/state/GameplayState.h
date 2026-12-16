#pragma once

#include <filesystem>
#include <memory>

#include <vector>

#include "engine/events/EventBus.h"
#include "engine/input/KeyBindings.h"
#include "engine/render/CameraView.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/state/GameplayIntent.h"
#include "pokemon_rpg/state/StateStackPresenter.h"

namespace pokemon_rpg
{
class GameSession;

class GameplayState : public engine::IGameState
{
public:
    // Uses the manifest's UI font.
    explicit GameplayState(GameContext ctx);
    // An empty fontPath means no font: text is not drawn.
    GameplayState(GameContext ctx, std::filesystem::path fontPath);
    ~GameplayState() override; // out of line: GameSession is incomplete here

    void OnEnter() override;
    void OnExit() override;
    void Update(const engine::FrameTime &frameTime) override;
    void Render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

private:
    GameContext ctx_;
    std::filesystem::path fontPath_;
    engine::FontHandle font_; // from the ResourceCache in OnEnter; invalid if fontPath_ is empty

    engine::KeyBindings<GameplayIntent> bindings_; // GameplayBindings::makeDefault()
    // The camera view of the last Render: Update turns the mouse into the
    // world aim with it (one frame of camera lag, ARCHITECTURE §9).
    engine::CameraView lastView_;
    // Before session_: the session's InteractionDirector holds a reference to it.
    StateStackPresenter presenter_;
    // Created in OnEnter, reset in OnExit.
    std::unique_ptr<GameSession> session_;
    // After session_, so they are released first; cleared in OnExit before the
    // session is reset. CombatantDamaged â†’ a damage popup (B08).
    std::vector<engine::Subscription> subs_;
};

} // namespace pokemon_rpg
