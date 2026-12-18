#pragma once

#include <filesystem>
#include <memory>
#include <optional>

#include <vector>

#include "engine/events/EventBus.h"
#include "engine/input/KeyBindings.h"
#include "engine/render/CameraView.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/state/FeedbackPopups.h"
#include "pokemon_rpg/state/GameplayIntent.h"
#include "pokemon_rpg/state/GameplayRenderer.h"
#include "pokemon_rpg/state/LevelUpNotice.h"
#include "pokemon_rpg/state/SendOutNotice.h"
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

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    // Under an overlay the session doesn't tick: its effects and popups play out
    // under a dialogue or the evolution, and hold in a menu the player opened.
    void updateBlocked(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

private:
    GameContext ctx_;
    std::filesystem::path fontPath_;
    engine::FontHandle font_; // from the ResourceCache in onEnter; invalid if fontPath_ is empty

    engine::KeyBindings<GameplayIntent> bindings_; // GameplayBindings::makeDefault()
    GameplayRenderer renderer_; // draws session_ each frame, from ctx_'s services
    // The pause menu or the inventory is open. All holds meanwhile: the inventory
    // covers the player, whose "+N HP" shows once it closes.
    bool menuOpen_ = false;
    // The camera view renderer_ returned last frame: update turns the mouse
    // into the world aim with it (one frame of camera lag, ARCHITECTURE §9).
    engine::CameraView lastView_;
    // Before session_: the session's InteractionDirector holds a reference to it.
    StateStackPresenter presenter_;
    // Created in onEnter, reset in onExit.
    std::unique_ptr<GameSession> session_;
    // Made in onEnter after session_ and reset in onExit before it: it holds a
    // reference to the session. After it, so it also goes before it on destruction.
    std::optional<FeedbackPopups> popups_;
    // The HUD's level-up notice; made and reset with popups_, for the same reason.
    std::optional<LevelUpNotice> levelUp_;
    // The line at a led team's next Pokemon; made and reset with the other two.
    std::optional<SendOutNotice> sentOut_;
};

} // namespace pokemon_rpg
