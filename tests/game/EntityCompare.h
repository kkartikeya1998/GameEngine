#pragma once
// Compares an entity of the old loaders (archetypes, makePlayer, MapSpawner)
// with the one a prefab gives. Used while both exist (until A09).
#include <doctest/doctest.h>

#include <typeinfo>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "game/ecs/animation/FloatingTextComponent.h"
#include "game/ecs/graphics/SpriteDepth.h"
#include "game/ecs/graphics/TextRenderComponent.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/lifetime/LifetimeComponent.h"
#include "game/ecs/movement/FreeMovementComponent.h"
#include "game/ecs/movement/MovementCapabilityComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/ecs/npc/TileRestrictionComponent.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/npc/WildSpawnComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"

namespace EntityCompare
{
    // The two entities may be in the same registry.
    struct Pair
    {
        const Registry &oldWorld;
        EntityID oldEntity;
        const Registry &newWorld;
        EntityID newEntity;
    };

    template <typename... Ts>
    void checkSamePresence(const Pair &pair)
    {
        const auto check = [](const char *component, bool inOld, bool inNew)
        {
            CAPTURE(component);
            CHECK(inNew == inOld);
        };
        (check(typeid(Ts).name(), pair.oldWorld.has<Ts>(pair.oldEntity), pair.newWorld.has<Ts>(pair.newEntity)), ...);
    }

    // Every component of the engine and the game, except the collider.
    inline void checkSameComponentsButCollider(const Pair &pair)
    {
        checkSamePresence<PositionComponent, VelocityComponent, DirectionComponent, SpriteAssetComponent,
                          SpriteFrameComponent, AnimationComponent, CameraComponent, FreeMovementComponent,
                          MovementCapabilityComponent, MovementStateComponent, WanderAIComponent,
                          TileRestrictionComponent, WildSpawnComponent, InteractableComponent, WorldItemComponent,
                          InventoryComponent, HealthComponent, PlayerControlComponent, FloatingTextComponent,
                          TextRenderComponent, LifetimeComponent>(pair);
    }

    inline void checkSameComponents(const Pair &pair)
    {
        checkSameComponentsButCollider(pair);
        checkSamePresence<CollisionComponent>(pair);
    }

    // Runs check(old, new) if both entities have a T.
    template <typename T, typename Check>
    void compare(const Pair &pair, Check check)
    {
        const T *oldValue = pair.oldWorld.get<T>(pair.oldEntity);
        const T *newValue = pair.newWorld.get<T>(pair.newEntity);
        if (oldValue && newValue)
            check(*oldValue, *newValue);
    }

    inline float depth(const Registry &world, EntityID entity)
    {
        return spriteDepth(*world.get<SpriteAssetComponent>(entity), *world.get<PositionComponent>(entity),
                           world.get<CollisionComponent>(entity));
    }

    // The values of every component both have, except the picture
    // (checkSamePicture) and the clip, which the old entities only choose at
    // their first update.
    inline void checkSameValues(const Pair &pair)
    {
        compare<PositionComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.x == o.x);
            CHECK(n.y == o.y);
        });
        compare<CollisionComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.offsetX == o.offsetX);
            CHECK(n.offsetY == o.offsetY);
            CHECK(n.width == o.width);
            CHECK(n.height == o.height);
            CHECK(n.solid == o.solid);
        });
        compare<SpriteAssetComponent>(pair, [&](const auto &o, const auto &n)
        {
            CHECK(n.renderScale == o.renderScale);
            CHECK(n.layer == o.layer);
            CHECK(depth(pair.newWorld, pair.newEntity) == doctest::Approx(depth(pair.oldWorld, pair.oldEntity)));
        });
        compare<VelocityComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.vx == o.vx);
            CHECK(n.vy == o.vy);
        });
        compare<DirectionComponent>(pair, [](const auto &o, const auto &n) { CHECK(n.facing == o.facing); });
        compare<MovementStateComponent>(pair, [](const auto &o, const auto &n) { CHECK(n.current == o.current); });
        compare<FreeMovementComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.speed == o.speed);
            CHECK(n.sprintMultiplier == o.sprintMultiplier);
        });
        compare<WanderAIComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.wanderSpeed == o.wanderSpeed);
            CHECK(n.state == o.state);
            CHECK(n.stateTimer == o.stateTimer);
        });
        compare<TileRestrictionComponent>(pair, [](const auto &o, const auto &n)
        {
            const bool same = n.allowedTiles == o.allowedTiles;
            CHECK(same);
        });
        compare<WildSpawnComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.speciesId == o.speciesId);
            CHECK(n.level == o.level);
        });
        compare<HealthComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.currentHP == o.currentHP);
            CHECK(n.maxHP == o.maxHP);
        });
        compare<InteractableComponent>(pair, [](const auto &o, const auto &n)
        { CHECK(n.interactionId == o.interactionId); });
        compare<WorldItemComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.itemId == o.itemId);
            CHECK(n.quantity == o.quantity);
        });
    }

    inline void checkSamePicture(const Pair &pair)
    {
        compare<SpriteFrameComponent>(pair, [](const auto &o, const auto &n)
        {
            CHECK(n.texturePath == o.texturePath);
            CHECK(n.textureRect == o.textureRect);
            CHECK(n.sourceTileSize == o.sourceTileSize);
        });
    }
}
