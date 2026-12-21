#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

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
// else does, D180) and draws it. The player's controls and menus are in the state
// right above it, which it swaps as a battle begins and ends (D182, D199):
// ExplorationState or BattleState, which also draws the battle's HUD. The debug keys
// are here, as they need nearly the whole session and work in both.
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
    // under a dialogue or the evolution, and hold (`stilled`) under a menu. A shake
    // runs out under any of them, so the picture never stays off.
    void updateBlocked(const engine::FrameTime &frameTime, bool stilled) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

    // The session between onEnter and onExit, else null. For tests, which set up
    // and inspect its world.
    GameSession *session() { return session_.get(); }

private:
    // Puts the state in control that fits: BattleState while a battle runs, else ExplorationState.
    void followMode();

    // Debug F9: the species with a form join by id, one per press, at the leader's
    // level. In a full team one takes the place of the first who waits, so that
    // all of them can be seen.
    void addDebugPokemon();
    // Debug F10: each of the team leads in turn.
    void nextDebugLeader();

    GameContext ctx_;
    std::filesystem::path fontPath_;
    engine::FontHandle font_; // from the ResourceCache in onEnter; invalid if fontPath_ is empty

    engine::KeyBindings<GameplayIntent> debug_; // GameplayBindings::makeDebug(); polled only in Debug builds
    // The state with the player's controls, on the stack right above this one (or
    // queued for it) from onEnter to onExit. Only followMode takes it off, and at
    // shutdown the stack, which then exits this state too; so it never dangles.
    const engine::IGameState *control_ = nullptr;
    bool battleControls_ = false; // control_ is a BattleState, not an ExplorationState
    std::string lastDebugSpecies_;    // the last one F9 added
    std::size_t nextDebugLeader_ = 0; // who leads at the next F10: a place among those who wait
    GameplayRenderer renderer_; // draws session_ each frame, from ctx_'s services
    CameraShake shake_; // of the picture, when the player is hit (D191)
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
