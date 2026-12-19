#pragma once

#include <filesystem>
#include <memory>
#include <optional>

#include <vector>

#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/state/CameraShake.h"
#include "pokemon_rpg/state/FeedbackPopups.h"
#include "pokemon_rpg/state/GameplayIntent.h"
#include "pokemon_rpg/state/GameplayRenderer.h"
#include "pokemon_rpg/state/LevelUpNotice.h"
#include "pokemon_rpg/state/StateStackPresenter.h"

namespace pokemon_rpg
{
class GameSession;

// ---------------------------------------------------------------------------
// GameplayState - the bottom of the stack: owns the session, ticks it (nobody
// else does, D180) and draws it. It has the player's controls and menus while
// no battle runs; in one BattleState does, which it opens and closes (D182) and
// which draws the battle's HUD.
// ---------------------------------------------------------------------------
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
    // under a dialogue or the evolution, and hold in a menu the player opened. A shake
    // runs out under any of them, so the picture never stays off.
    void updateBlocked(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

    // The session between onEnter and onExit, else null. For tests, which set up
    // and inspect its world.
    GameSession *session() { return session_.get(); }

private:
    // Opens or closes BattleState, so that one is on the stack while a battle runs.
    void followBattle();

    GameContext ctx_;
    std::filesystem::path fontPath_;
    engine::FontHandle font_; // from the ResourceCache in onEnter; invalid if fontPath_ is empty

    engine::KeyBindings<GameplayIntent> exploration_; // GameplayBindings::makeExploration(); not polled in a battle
    engine::KeyBindings<GameplayIntent> debug_;       // GameplayBindings::makeDebug(); polled only in Debug builds
    // The BattleState it pushed, on the stack (or queued for it) while not null.
    // Only followBattle takes it off, and at shutdown the stack, which then exits
    // this state too; so it never dangles.
    engine::IGameState *battle_ = nullptr;
    GameplayRenderer renderer_; // draws session_ each frame, from ctx_'s services
    CameraShake shake_; // of the picture, when the player is hit (D191)
    // The pause menu or the inventory, opened here, is open. All holds meanwhile: the inventory
    // covers the player, whose "+N HP" shows once it closes.
    bool menuOpen_ = false;
    // Before session_: the session's InteractionDirector holds a reference to it.
    StateStackPresenter presenter_;
    // Created in onEnter, reset in onExit.
    std::unique_ptr<GameSession> session_;
    // Made in onEnter after session_ and reset in onExit before it: it holds a
    // reference to the session. After it, so it also goes before it on destruction.
    std::optional<FeedbackPopups> popups_;
    // The HUD's level-up notice; made and reset with popups_, for the same reason.
    std::optional<LevelUpNotice> levelUp_;
    // Between onEnter and onExit; last, so its handlers go before the members they reach.
    engine::SubscriptionSet subs_;
};

} // namespace pokemon_rpg
