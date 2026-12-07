#pragma once

#include <memory>
#include <string>
#include "game/core/GameContext.h"
#include "engine/input/KeyBindings.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "game/gameplay/GameController.h"
#include "game/events/GameplayEventHandler.h"
#include "game/ecs/interaction/InteractionManager.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/state/IGameState.h"

class GameplayState : public IGameState
{
public:
    explicit GameplayState(
        GameContext ctx,
        std::filesystem::path fontPath = Assets::Fonts::PIXFAY);

    void OnEnter() override;
    void OnExit() override;
    void Update(const FrameTime &frameTime) override;
    void Render(RenderSystem &renderSystem, const FrameTime &frameTime) override;

private:
    GameContext ctx_;
    AnimationSystem animationSystem_;
    std::filesystem::path fontPath_;
    sf::Font font_;
    bool fontLoaded_ = false;

    KeyBindings<PlayerControlComponent> bindings_;
    // Session objects, created in OnEnter in this order and reset in reverse
    // in OnExit: interactions_ holds a grant function bound to the controller's
    // InventoryService, and eventHandler_ holds interactions_.
    std::unique_ptr<GameController> controller_;
    std::unique_ptr<InteractionManager> interactions_;
    std::unique_ptr<GameplayEventHandler> eventHandler_;
    EntityID cameraEntity_{};
};