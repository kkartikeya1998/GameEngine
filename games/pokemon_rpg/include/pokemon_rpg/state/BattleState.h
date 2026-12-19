#pragma once

#include "engine/input/KeyBindings.h"
#include "engine/resources/ResourceHandles.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/state/BattleHudRenderer.h"
#include "pokemon_rpg/state/GameplayIntent.h"
#include "pokemon_rpg/state/SendOutNotice.h"

namespace pokemon_rpg
{
class GameSession;

// ---------------------------------------------------------------------------
// BattleState — the player's side of a battle (D179): its controls, the aim,
// the menus and its HUD, for as long as one runs. It sits above GameplayState, which
// goes on updating below it and is the only one to tick the session (D180);
// this only steers it.
//
// GameplayState opens and closes it by BattleDirector::isRunning() (D182). It
// may still be there for a frame after a map change ended the battle: steering
// does no harm then, and nothing is drawn.
// ---------------------------------------------------------------------------
class BattleState : public engine::IGameState
{
public:
    // The session is GameplayState's, which is below this one on the stack and
    // so outlives it. The one exception to "overlays get services" (D180).
    // `font` is GameplayState's, from the ResourceCache; invalid: no text is drawn.
    BattleState(GameContext ctx, GameSession &session, engine::FontHandle font);

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    // The battle's HUD, over the world GameplayState has drawn.
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;
    // Only in a frame whose update opened a menu: the world stops at once, not
    // when the menu is on the stack.
    bool blocksUpdateBelow() const override { return openedMenu_; }

private:
    GameContext ctx_;
    GameSession &session_;
    engine::KeyBindings<GameplayIntent> bindings_; // GameplayBindings::makeBattle()
    bool openedMenu_ = false;
    engine::FontHandle font_;
    BattleHudRenderer hud_; // draws session_'s battle each frame, from ctx_'s services
    SendOutNotice sentOut_; // the line at a led team's next Pokemon; goes with this state
};

} // namespace pokemon_rpg
