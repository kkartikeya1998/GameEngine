#pragma once

#include "engine/input/KeyBindings.h"
#include "game/ui/MenuCommands.h"
#include "game/ui/Panel.h"
#include "engine/ecs/Registry.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/core/GameContext.h"
#include "game/events/GameEvents.h"

#include <string>

class InputManager;

struct InventoryActionContext
{
    InventoryComponent *inventory;
    const AssetDatabase &assets;
    EntityID player;
    StateMachine<IGameState> &stateMachine;
    EventQueue<GameEvent> &events;
};

class InventoryState : public IGameState
{
public:
    InventoryState(GameContext ctx,
                   Registry &registry,
                   EntityID player,
                   bool *openFlag = nullptr,
                   std::filesystem::path fontPath = {});

    void OnEnter() override;
    void OnExit() override;
    void Update(float dt) override;
    void Render(RenderSystem &renderSystem, float dt) override;

private:
    void RefreshOptions();

    GameContext ctx_;
    Registry &registry_;
    EntityID player_;

    bool *openFlag_;
    bool needsRefresh_ = false;

    KeyBindings<MenuContext> navInput_;
    Panel<InventoryActionContext> panel_;

    std::filesystem::path fontPath_;
};