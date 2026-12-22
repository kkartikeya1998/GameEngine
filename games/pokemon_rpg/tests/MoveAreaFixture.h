#pragma once
#include <doctest/doctest.h>
// What the tests of BurstSystem and ConeSystem share: fighters with a footprint of
// 16 x 8 around their position, 40 high, on an open map of 20 x 20 tiles of 64 px.
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/physics/SpatialIndex.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
struct MoveAreaFixture
{
    static constexpr float kDt = 1.f / 60.f;

    engine::Registry registry;
    Map map{20, 20, 64};
    engine::SpatialIndex spatial;
    SessionNavigation navigation{map, registry, spatial};
    std::vector<MoveHit> hits;
    engine::EntityID user = fighter({400.f, 400.f}, BattleSide::Player);

    // With the middle of its footprint at `at`.
    engine::EntityID box(engine::Vec2f at, float width, float depth, float height)
    {
        const engine::EntityID id = registry.create();
        registry.add<engine::PositionComponent>(id, at.x, at.y + depth / 2.f);
        auto &collision = registry.add<engine::CollisionComponent>(id, 0.f, 0.f, width, depth);
        collision.sizeZ = height;
        spatial.insert(id, collision.resolve(at.x, at.y + depth / 2.f));
        return id;
    }

    engine::EntityID fighter(engine::Vec2f at, BattleSide side = BattleSide::Opponent)
    {
        const engine::EntityID id = box(at, 16.f, 8.f, 40.f);
        registry.add<engine::VelocityComponent>(id);
        registry.add<MovementStateComponent>(id);
        registry.add<ElevationComponent>(id);
        registry.add<ActionComponent>(id);
        registry.add<CombatantComponent>(id).side = side;
        return id;
    }

    ActionComponent &action(engine::EntityID id) { return *registry.get<ActionComponent>(id); }
    void start(const MotionState &motion) { REQUIRE(ActorAction::start(action(user), UsingMove{{}, "attack", motion})); }
    // `id` flies from now on, `z` above the ground.
    void fly(engine::EntityID id, float z, bool landing = false)
    {
        registry.add<LocomotionComponent>(id).mode = Flying{landing};
        registry.get<ElevationComponent>(id)->z = z;
    }
    bool wasHit(engine::EntityID id) const
    {
        for (const MoveHit &hit : hits)
            if (hit.target == id && !hit.noEffect)
                return true;
        return false;
    }
    // How often `id` was told that the move does nothing to it, as it flies.
    int timesWithoutEffect(engine::EntityID id) const
    {
        int times = 0;
        for (const MoveHit &hit : hits)
            times += hit.target == id && hit.noEffect == NoEffectReason::Flying ? 1 : 0;
        return times;
    }
    engine::Vec2f at(engine::EntityID id)
    {
        const auto *pos = registry.get<engine::PositionComponent>(id);
        return {pos->x, pos->y};
    }
};
} // namespace pokemon_rpg
