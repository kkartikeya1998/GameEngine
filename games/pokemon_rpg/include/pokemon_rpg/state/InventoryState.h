#pragma once

#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/Panel.h"
#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/state/UiContext.h"

#include <string>

namespace engine { class AssetDatabase; }
namespace engine { class InputManager; }

namespace pokemon_rpg
{
class InventoryService;

struct InventoryActionContext
{
    InventoryService &inventory;
    engine::EntityID player;
    engine::StateMachine<engine::IGameState> &stateMachine;
};

class InventoryState : public engine::IGameState
{
public:
    // `assets` (the items' names) is the engine's, which outlives every state.
    // `inventory` is owned by the GameplayState below this overlay on the
    // stack, which outlives it (the overlay is popped first).
    InventoryState(UiContext ui,
                   const engine::AssetDatabase &assets,
                   InventoryService &inventory,
                   engine::EntityID player);

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;
    // It covers the player, whose "+N HP" shows once it closes.
    bool stillsBelow() const override { return true; }

private:
    void refreshOptions();

    UiContext ui_;
    const engine::AssetDatabase &assets_;
    InventoryService &inventory_;
    engine::EntityID player_;

    engine::KeyBindings<MenuContext> navInput_;
    Panel<InventoryActionContext> panel_;
};

} // namespace pokemon_rpg
