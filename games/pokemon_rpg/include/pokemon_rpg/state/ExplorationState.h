#pragma once

#include <functional>
#include <memory>

#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/state/GameplayIntent.h"
#include "pokemon_rpg/state/UiContext.h"

namespace engine { class AssetDatabase; }

namespace pokemon_rpg
{
class GameSession;
class InventoryService;
class PlayerInput;

// ---------------------------------------------------------------------------
// ExplorationState — the player's side of the world while no battle runs (D199):
// its controls and the menus. BattleState's counterpart: one of the two is right
// above GameplayState, which goes on updating below it, is the only one to tick
// the session (D180), and swaps them (D182). This steers the player and can't
// change anything else (D197).
//
// It may still be there for a frame after a battle began: steering does no harm
// then, and it has no attacks.
// ---------------------------------------------------------------------------
class ExplorationState : public engine::IGameState
{
public:
    // `session` is GameplayState's, which is below this one on the stack and so
    // outlives it; `player` and `inventory` (for the inventory menu) are the session's.
    // Application owns `assets`, which outlives every state. `makeTeam` makes the
    // team's screen for the player there is when it is called, so this state needn't
    // be able to change the team.
    using MakeTeamFn = std::function<std::unique_ptr<engine::IGameState>()>;
    ExplorationState(UiContext ui, const engine::AssetDatabase &assets, const GameSession &session,
                     PlayerInput &player, InventoryService &inventory, MakeTeamFn makeTeam);

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    // Nothing: GameplayState draws the world and the player's HUD, which a battle has too.
    void render(engine::RenderSystem &, const engine::FrameTime &) override {}
    // Only in a frame whose update opened a menu: the world stops at once, not
    // when the menu is on the stack.
    bool blocksUpdateBelow() const override { return openedMenu_; }
    // In that frame it blocks in the menu's place, so it answers as the menu will.
    bool stillsBelow() const override { return openedMenu_; }

private:
    // For their owners, see the constructor.
    UiContext ui_;
    const engine::AssetDatabase &assets_; // the items' names in the inventory menu
    const GameSession &session_;
    PlayerInput &player_;
    InventoryService &inventory_;
    MakeTeamFn makeTeam_;
    engine::KeyBindings<GameplayIntent> bindings_; // GameplayBindings::makeExploration()
    // Pushes the menu `intent` asks for, one at most. Returns whether it did.
    bool openMenu(const GameplayIntent &intent);

    bool openedMenu_ = false;
};

} // namespace pokemon_rpg
