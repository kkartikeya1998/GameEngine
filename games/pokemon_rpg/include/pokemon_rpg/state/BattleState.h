#pragma once

#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/state/GameplayIntent.h"

namespace pokemon_rpg
{
class GameSession;

// ---------------------------------------------------------------------------
// BattleState — the player's side of a battle (D179): its controls, the aim
// and the menus, for as long as one runs. It sits above GameplayState, which
// goes on updating below it and is the only one to tick the session (D180);
// this only steers it.
//
// GameplayState opens and closes it by BattleDirector::isRunning() (D182). It
// may still be there for a frame after a map change ended the battle: steering
// does no harm then.
// ---------------------------------------------------------------------------
class BattleState : public engine::IGameState
{
public:
    // The session is GameplayState's, which is below this one on the stack and
    // so outlives it. The one exception to "overlays get services" (D180).
    BattleState(GameContext ctx, GameSession &session);

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &, const engine::FrameTime &) override {} // GameplayState draws the battle
    // Only in a frame whose update opened a menu: the world stops at once, not
    // when the menu is on the stack.
    bool blocksUpdateBelow() const override { return openedMenu_; }

private:
    GameContext ctx_;
    GameSession &session_;
    engine::KeyBindings<GameplayIntent> bindings_; // GameplayBindings::makeBattle()
    bool openedMenu_ = false;
};

} // namespace pokemon_rpg
