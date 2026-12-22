#pragma once

#include "engine/input/KeyBindings.h"
#include "engine/resources/ResourceHandles.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/state/BattleHudRenderer.h"
#include "pokemon_rpg/state/GameplayIntent.h"
#include "pokemon_rpg/state/SendOutNotice.h"
#include "pokemon_rpg/state/UiContext.h"

namespace engine { class AssetDatabase; }
namespace engine { class EventBus; }

namespace pokemon_rpg
{
class GameSession;
class InventoryService;
class PlayerInput;
struct GameConfig;

// ---------------------------------------------------------------------------
// BattleState — the player's side of a battle (D179): its controls, the aim,
// the menus and its HUD, for as long as one runs. It sits above GameplayState, which
// goes on updating below it and is the only one to tick the session (D180);
// this reads the session and steers the player, and can't change anything else (D197).
//
// GameplayState puts it in ExplorationState's place while BattleDirector::isRunning()
// (D182, D199). It may still be there for a frame after a map change ended the
// battle: steering does no harm then, and nothing is drawn.
// ---------------------------------------------------------------------------
class BattleState : public engine::IGameState
{
public:
    // `session` is GameplayState's, which is below this one on the stack and so
    // outlives it; `player` and `inventory` (for the inventory menu) are the session's.
    // Application owns `assets`, PokemonGame `events` and `config`; they outlive every state.
    // `font` is GameplayState's, from the ResourceCache; invalid: no text is drawn.
    BattleState(UiContext ui, const engine::AssetDatabase &assets, engine::EventBus &events, const GameConfig &config,
                const GameSession &session, PlayerInput &player, InventoryService &inventory, engine::FontHandle font);

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    // The battle's HUD, over the world GameplayState has drawn.
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;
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
    engine::KeyBindings<GameplayIntent> bindings_; // GameplayBindings::makeBattle()
    bool openedMenu_ = false;
    engine::FontHandle font_;
    BattleHudRenderer hud_; // draws session_'s battle each frame
    SendOutNotice sentOut_; // the line at a led team's or the player's next Pokemon; goes with this state
};

} // namespace pokemon_rpg
