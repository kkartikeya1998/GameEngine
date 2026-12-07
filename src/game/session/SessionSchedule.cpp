#include "game/session/SessionSchedule.h"

#include <format>
#include <string>

#include <SFML/Graphics/Rect.hpp>

#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/ecs/systems/CameraSystem.h"
#include "engine/ecs/systems/DirectionSystem.h"
#include "engine/ecs/systems/VelocityIntegrationSystem.h"
#include "engine/logging/Logger.h"
#include "engine/math/AABB.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/domain/interaction/InteractionDirector.h"
#include "game/ecs/animation/FloatingTextSystem.h"
#include "game/ecs/animation/MovementAnimationSystem.h"
#include "game/ecs/collision/CollisionSystem.h"
#include "game/ecs/interaction/InteractionSystem.h"
#include "game/ecs/interaction/ItemPickupSystem.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/ecs/movement/MovementSystem.h"
#include "game/ecs/npc/CreatureAISystem.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "game/ecs/tbd/LifetimeSystem.h"
#include "game/world/Map.h"

namespace
{
    // World bounds (pixels) the gameplay camera is clamped to.
    sf::FloatRect mapWorldBounds(const Map &map)
    {
        return sf::FloatRect{{0.f, 0.f},
                             {static_cast<float>(map.getWidth()) * map.getTileSize(),
                              static_cast<float>(map.getHeight()) * map.getTileSize()}};
    }

    void playerMovement(SessionContext &ctx, float dt)
    {
        const EntityID player = ctx.player;
        MovementSystem::update(ctx.registry, player, ctx.map, dt,
                               [&ctx, player](const AABB &box)
                               { return CollisionSystem::isAreaBlocked(ctx.registry, box, player); },
                               &ctx.intent);
    }

    void aiMovement(SessionContext &ctx, float dt)
    {
        for (EntityID id : ctx.registry.view<WanderAIComponent>())
        {
            MovementSystem::update(ctx.registry, id, ctx.map, dt,
                                   [&ctx, id](const AABB &box)
                                   { return CollisionSystem::isAreaBlocked(ctx.registry, box, id); });
        }
    }

    // Grants every world item the player's box overlaps.
    void itemPickups(SessionContext &ctx)
    {
        Registry &registry = ctx.registry;
        auto *playerPos = registry.get<PositionComponent>(ctx.player);
        if (!playerPos)
            return;
        auto *playerCol = registry.get<CollisionComponent>(ctx.player);
        AABB playerBox = playerCol ? playerCol->resolve(playerPos->x, playerPos->y)
                                   : AABB{playerPos->x, playerPos->y, 0.f, 0.f};

        for (EntityID id : registry.view<WorldItemComponent, PositionComponent>())
        {
            auto *itemPos = registry.get<PositionComponent>(id);
            auto *itemCol = registry.get<CollisionComponent>(id);
            AABB itemBox = itemCol ? itemCol->resolve(itemPos->x, itemPos->y)
                                   : AABB{itemPos->x, itemPos->y, ctx.config.tileSize, ctx.config.tileSize};

            if (playerBox.intersects(itemBox))
                ItemPickupSystem::pickup(registry, ctx.grantItem, ctx.player, id);
        }
    }

    void camera(SessionContext &ctx)
    {
        auto *pos = ctx.registry.get<PositionComponent>(ctx.player);
        auto *cam = ctx.registry.get<CameraComponent>(ctx.camera);
        if (pos && cam)
            CameraSystem::update(*pos, mapWorldBounds(ctx.map), *cam);
    }
}

void buildSessionSchedule(SessionScheduler &s)
{
    // Simulation, once per fixed step with fixedDt.
    s.add(Stage::FixedUpdate, "PlayerMovement", playerMovement);
    s.add(Stage::FixedUpdate, "CreatureAI",
          [](SessionContext &ctx, float dt) { CreatureAISystem::update(ctx.registry, ctx.config, ctx.random, dt); });
    s.add(Stage::FixedUpdate, "AIMovement", aiMovement);
    // After every velocity of the step is set (player and AI), so facing is
    // resolved once per step for everyone, including diagonal wander moves.
    s.add(Stage::FixedUpdate, "Direction", [](SessionContext &ctx, float) { DirectionSystem::update(ctx.registry); });
    // Drifting entities (popups). Entities with a MovementStateComponent are
    // moved by MovementSystem with collision instead.
    s.add(Stage::FixedUpdate, "VelocityIntegration", [](SessionContext &ctx, float dt)
          { VelocityIntegrationSystem::update<MovementStateComponent>(ctx.registry, dt); });
    s.add(Stage::FixedUpdate, "ItemPickup", [](SessionContext &ctx, float) { itemPickups(ctx); });
    s.add(Stage::FixedUpdate, "InteractionDetect", [](SessionContext &ctx, float)
          { InteractionSystem::Update(ctx.registry, ctx.player, ctx.events, ctx.intent); });
    s.add(Stage::FixedUpdate, "Lifetime", [](SessionContext &ctx, float dt) { LifetimeSystem::update(ctx.registry, dt); });
    // Last: a press acts in the first fixed step after it, and only once,
    // however many steps the frame runs (a frame with none keeps it).
    s.add(Stage::FixedUpdate, "ConsumeInputPresses", [](SessionContext &ctx, float)
          {
              ctx.intent.interactRequested = false;
              ctx.intent.jumpRequested = false;
          });

    // Update: timed interaction steps, once per frame with the frame dt.
    s.add(Stage::Update, "InteractionDirector",
          [](SessionContext &ctx, float dt) { ctx.interactions.update(dt); });

    s.add(Stage::PostUpdate, "MovementAnimation",
          [](SessionContext &ctx, float) { MovementAnimationSystem::update(ctx.registry); });
    s.add(Stage::PostUpdate, "FloatingText", [](SessionContext &ctx, float) { FloatingTextSystem::update(ctx.registry); });

    s.add(Stage::Presentation, "Animation", [](SessionContext &ctx, float dt) { ctx.animation.update(ctx.registry, dt); });
    s.add(Stage::Presentation, "Camera", [](SessionContext &ctx, float) { camera(ctx); });
}

void logSessionSchedule(const SessionScheduler &scheduler)
{
    for (Stage stage : {Stage::Input, Stage::FixedUpdate, Stage::Update, Stage::PostUpdate, Stage::Presentation})
    {
        std::string names;
        for (std::string_view name : scheduler.order(stage))
        {
            if (!names.empty())
                names += " -> ";
            names += name;
        }
        LOG_DEBUG(std::format("Session schedule {}: {}", stageName(stage), names.empty() ? "(none)" : names));
    }
}
