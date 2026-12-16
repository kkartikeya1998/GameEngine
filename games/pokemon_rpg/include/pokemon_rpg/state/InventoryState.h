#pragma once

#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/Panel.h"
#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/core/GameContext.h"

#include <string>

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
    // `inventory` is owned by the GameplayState below this overlay on the
    // stack, which outlives it (the overlay is popped first).
    InventoryState(GameContext ctx,
                   InventoryService &inventory,
                   engine::EntityID player,
                   std::filesystem::path fontPath = {});

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

private:
    void refreshOptions();

    GameContext ctx_;
    InventoryService &inventory_;
    engine::EntityID player_;

    engine::KeyBindings<MenuContext> navInput_;
    Panel<InventoryActionContext> panel_;

    std::filesystem::path fontPath_;
    engine::FontHandle font_; // from ctx_.engine.resources at first render
};

} // namespace pokemon_rpg
