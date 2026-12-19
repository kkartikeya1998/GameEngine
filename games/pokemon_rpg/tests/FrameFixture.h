#pragma once
// A session whose frames are recorded (FrameRecorder.h), on the scene "start" of
// fixtures/session/ (TestSession.h), for the tests of GameplayRenderer and
// BattleHudRenderer. The fixture's images (and the player's "player.png") don't
// exist, so tiles and sprites use the cache's placeholder texture.
#include <doctest/doctest.h>

#include <memory>
#include <optional>

#include "FrameRecorder.h"
#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/events/EventBus.h"
#include "engine/input/InputManager.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/BattleHudRenderer.h"
#include "pokemon_rpg/state/GameplayRenderer.h"

namespace pokemon_rpg
{
inline GameConfig frameConfig()
{
    GameConfig config;
    config.battle.ending = 0.f;
    config.tileSize = TestSession::kTileSize;
    config.battle.aimMarker.color = kAimColor;
    return config;
}

// The session on "start" with every part of a frame: the player is a sprite
// with a flash and a collider, a combatant with a health bar (although no battle
// runs until startBattle) and a creature for the HUD, and a text entity stands
// on it. The camera is centred on the player, and the input has no window size,
// so the aim is the view's centre: the bar, the marker and the text share their
// depth (the player's y) and keep the order they were submitted in.
struct FrameFixture
{
    TestSession loaded;
    engine::EventBus events;
    GameConfig config = frameConfig();
    TestPresenter presenter; // outlives the session, as GameplayState's does
    std::unique_ptr<GameSession> session;
    engine::FileSystemAssetResolver resolver{""};
    engine::ResourceCache resources{resolver};
    engine::InputManager input;
    Frame frame;
    engine::RenderSystem renderSystem{std::make_unique<FrameRecorder>(frame), resources, TestSession::kTileSize};
    GameplayRenderer renderer{resources, loaded.assets, config};
    BattleHudRenderer hud{loaded.assets, input, config};
    engine::CameraView camera;

    FrameFixture()
    {
        session = std::make_unique<GameSession>(
            SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter, loaded.content},
            "start");
        engine::Registry &registry = session->world().registry();
        const engine::EntityID player = session->player();
        const engine::PositionComponent position = *registry.get<engine::PositionComponent>(player);

        registry.add<engine::SpriteAssetComponent>(player, "player", engine::RenderLayer::Characters);
        registry.add<engine::SpriteFrameComponent>(player, "idle", "player.png", engine::IntRect{{0, 0}, {16, 16}}, 16);
        registry.add<SpriteFlashComponent>(player, 0.5f);
        registry.add<CombatantComponent>(player);
        registry.add<HealthBarComponent>(player);
        registry.add<CreatureComponent>(player, loaded.assets.handle<Species>("bulbasaur"), 5);

        const engine::EntityID text = registry.create();
        registry.add<engine::PositionComponent>(text, position.x, position.y);
        registry.add<TextRenderComponent>(text, TextRenderComponent{"hello"});

        engine::CameraComponent *cam = registry.get<engine::CameraComponent>(session->camera());
        REQUIRE(cam != nullptr);
        cam->centerX = position.x;
        cam->centerY = position.y;
        cam->viewWidth = 1024.f;
        cam->viewHeight = 576.f;
        camera = engine::CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight};
    }

    engine::PositionComponent playerPosition() const
    {
        return *session->world().registry().get<engine::PositionComponent>(session->player());
    }

    // Starts the player's battle against a wild charmander where it stands, which is returned.
    engine::EntityID startBattle()
    {
        engine::Registry &registry = session->world().registry();
        const engine::PositionComponent at = playerPosition();
        const engine::EntityID wild = registry.create();
        registry.add<engine::PositionComponent>(wild, at.x, at.y);
        registry.add<CreatureComponent>(wild, loaded.assets.handle<Species>("charmander"), 3);
        registry.add<HealthComponent>(wild, 10, 10);
        events.publish(InteractionRequested::one(session->player(), wild, "battleThenGift"));
        events.dispatch();
        REQUIRE(session->battles().isRunning());
        return wild;
    }

    // One frame of the world alone, as GameplayState draws it; the view render returned.
    engine::CameraView drawWorld(engine::FontHandle font, engine::Vec2f shake = {})
    {
        frame = Frame{};
        renderSystem.beginFrame();
        const engine::CameraView view = renderer.render(renderSystem, *session, font, std::nullopt, shake);
        renderSystem.endFrame();
        return view;
    }

    // One frame of the world and the battle's HUD over it, in the order of the
    // stack: GameplayState, then BattleState.
    void drawBoth(engine::FontHandle font, std::optional<SendOutNoticeRenderer::Notice> sentOut = std::nullopt,
                  engine::Vec2f shake = {})
    {
        frame = Frame{};
        renderSystem.beginFrame();
        renderer.render(renderSystem, *session, font, std::nullopt, shake);
        hud.render(renderSystem, *session, font, sentOut);
        renderSystem.endFrame();
    }
};

} // namespace pokemon_rpg
