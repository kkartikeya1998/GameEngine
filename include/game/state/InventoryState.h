#pragma once

#include "engine/input/KeyBindings.h"
#include "game/ui/MenuCommands.h"
#include "game/ui/Panel.h"
#include "engine/ecs/EntityID.h"
#include "game/core/GameContext.h"

#include <string>

class InputManager;
class InventoryService;

struct InventoryActionContext
{
    InventoryService &inventory;
    EntityID player;
    StateMachine<IGameState> &stateMachine;
};

class InventoryState : public IGameState
{
public:
    // `inventory` is owned by the GameplayState below this overlay on the
    // stack, which outlives it (the overlay is popped first).
    InventoryState(GameContext ctx,
                   InventoryService &inventory,
                   EntityID player,
                   bool *openFlag = nullptr,
                   std::filesystem::path fontPath = {});

    void OnEnter() override;
    void OnExit() override;
    void Update(const FrameTime &frameTime) override;
    void Render(RenderSystem &renderSystem, const FrameTime &frameTime) override;

private:
    void RefreshOptions();

    GameContext ctx_;
    InventoryService &inventory_;
    EntityID player_;

    bool *openFlag_;

    KeyBindings<MenuContext> navInput_;
    Panel<InventoryActionContext> panel_;

    std::filesystem::path fontPath_;
    FontHandle font_; // from ctx_.engine.resources at first Render
};