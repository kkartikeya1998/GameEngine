// Tests for MoveMotionSystem (pokemon_rpg/ecs/battle/MoveMotionSystem.h): the dash
// against a fake INavigationQuery and a real SpatialIndex (B09, D52). The
// attacker stands at (100, 100) with a 16 x 16 box (x 92–108); a dash is
// 192 px long at 896 px/s (Tackle: 3 tiles at 14 tiles/s, 64 px tiles).
#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

#include "engine/assets/AssetDatabase.h"
#include "engine/core/EngineConfig.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "pokemon_rpg/ecs/animation/MovementAnimationSystem.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/DashComponent.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AnimationComponent;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;

namespace
{
    constexpr float kDt = 1.f / 60.f;
    constexpr Vec2f kOrigin{100.f, 100.f};

    // Free everywhere except the walls (boxes no entity may overlap).
    struct FakeNavigation final : INavigationQuery
    {
        std::vector<AABB> walls;
        // Solid boxes that block even a box only touching them: a contact point rounded a hair into a solid target.
        std::vector<AABB> touchBlocks;

        bool inBounds(const AABB &) const override { return true; }
        bool isPassable(const AABB &box, Traversal) const override
        {
            return std::ranges::none_of(walls, [&](const AABB &wall) { return wall.intersects(box); });
        }
        bool isBlocked(const Volume &volume, EntityID) const override
        {
            const AABB &box = volume.footprint;
            return std::ranges::any_of(touchBlocks, [&](const AABB &b)
            {
                return box.x <= b.x + b.width && box.x + box.width >= b.x && box.y <= b.y + b.height &&
                       box.y + box.height >= b.y;
            });
        }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    struct Fixture
    {
        Registry registry;
        FakeNavigation navigation;
        SpatialIndex spatial;
        std::vector<MoveHit> hits;
        EntityID attacker = fighter(kOrigin.x, kOrigin.y, BattleSide::Player, 16.f);

        EntityID fighter(float x, float y, BattleSide side, float width)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, width, 16.f);
            registry.add<VelocityComponent>(id);
            registry.add<DirectionComponent>(id);
            registry.add<MovementStateComponent>(id);
            registry.add<CombatantComponent>(id).side = side;
            const auto *pos = registry.get<PositionComponent>(id);
            spatial.insert(id, registry.get<CollisionComponent>(id)->resolve(pos->x, pos->y));
            return id;
        }

        void dash(Vec2f dir, float speed = 896.f, float range = 192.f)
        {
            DashComponent d;
            d.origin = kOrigin;
            d.dir = dir;
            d.maxDistance = range;
            d.speed = speed;
            registry.add<DashComponent>(attacker, d);
        }

        Vec2f at() const
        {
            const auto *pos = registry.get<PositionComponent>(attacker);
            return {pos->x, pos->y};
        }

        // Steps until the dash is over (at most 120 steps); the farthest x reached.
        float run()
        {
            float farthest = at().x;
            for (int i = 0; i < 120 && registry.has<DashComponent>(attacker); ++i)
            {
                MoveMotionSystem::update(registry, navigation, spatial, hits, kDt);
                farthest = std::max(farthest, at().x);
            }
            return farthest;
        }
    };
}

TEST_SUITE("MoveMotion")
{
    TEST_CASE("a dash stops exactly at the target's collider, hits it once, and returns to the exact origin")
    {
        Fixture f;
        const EntityID target = f.fighter(200.f, 100.f, BattleSide::Opponent, 16.f); // box x 192–208
        f.dash({1.f, 0.f});

        const float farthest = f.run();
        CHECK(farthest == doctest::Approx(184.f)); // the attacker's right edge (x + 8) on 192
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].attacker == f.attacker);
        CHECK(f.hits[0].target == target);
        CHECK_FALSE(f.registry.has<DashComponent>(f.attacker));
        CHECK(f.at() == kOrigin);
    }

    TEST_CASE("a dash still hits a solid target whose box the contact point rounds into, stopping a hair short")
    {
        Fixture f;
        const EntityID target = f.fighter(200.f, 100.f, BattleSide::Opponent, 16.f); // box x 192–208
        f.navigation.touchBlocks.push_back(AABB{192.f, 84.f, 16.f, 16.f});
        f.dash({1.f, 0.f});

        const float farthest = f.run();
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == target);
        CHECK(farthest < 184.f);
        CHECK(farthest > 184.f - 0.1f);
        CHECK(f.at() == kOrigin);
    }

    TEST_CASE("a dash that touches nothing turns at its range and comes back")
    {
        Fixture f;
        f.fighter(400.f, 100.f, BattleSide::Opponent, 16.f); // beyond 100 + 192 + 8
        f.dash({1.f, 0.f});

        CHECK(f.run() == doctest::Approx(292.f));
        CHECK(f.hits.empty());
        CHECK(f.at() == kOrigin);
    }

    TEST_CASE("a wall stops the dash just before it, without a hit")
    {
        Fixture f;
        f.navigation.walls.push_back(AABB{150.f, 0.f, 50.f, 200.f});
        f.fighter(220.f, 100.f, BattleSide::Opponent, 16.f); // behind the wall
        f.dash({1.f, 0.f});

        const float farthest = f.run();
        CHECK(farthest <= 142.f); // its box ends at the wall
        CHECK(farthest > 142.f - 8.f); // within one sub-step of it
        CHECK(f.hits.empty());
        CHECK(f.at() == kOrigin);
    }

    TEST_CASE("only the first opposing combatant is hit, and allies and bystanders are passed through")
    {
        Fixture f;
        const EntityID ally = f.fighter(140.f, 100.f, BattleSide::Player, 16.f);
        const EntityID bystander = f.registry.create(); // a box, not a combatant
        f.registry.add<PositionComponent>(bystander, 160.f, 100.f);
        f.registry.add<CollisionComponent>(bystander, 0.f, 0.f, 16.f, 16.f, false);
        f.spatial.insert(bystander, AABB{152.f, 84.f, 16.f, 16.f});
        const EntityID first = f.fighter(200.f, 100.f, BattleSide::Opponent, 16.f);
        f.fighter(230.f, 100.f, BattleSide::Opponent, 16.f);
        f.dash({1.f, 0.f});

        f.run();
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == first);
        CHECK(f.registry.alive(ally));
        CHECK(f.at() == kOrigin);
    }

    TEST_CASE("a fast dash can't pass through a thin collider")
    {
        Fixture f;
        const EntityID thin = f.fighter(200.f, 100.f, BattleSide::Opponent, 2.f); // box x 199–201
        f.dash({1.f, 0.f}, 12000.f, 300.f); // 200 px per step

        const float farthest = f.run();
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == thin);
        CHECK(farthest == doctest::Approx(191.f));
        CHECK(f.at() == kOrigin);
    }

    TEST_CASE("a diagonal dash hits a target off the axis")
    {
        Fixture f;
        f.fighter(180.f, 180.f, BattleSide::Opponent, 16.f);
        const float d = 0.70710678f;
        f.dash({d, d});
        f.run();
        CHECK(f.hits.size() == 1);
        CHECK(f.at() == kOrigin);
    }

    TEST_CASE("the battle ending mid-dash snaps the dasher back to its origin and stops it")
    {
        Fixture f;
        f.fighter(400.f, 100.f, BattleSide::Opponent, 16.f);
        f.dash({1.f, 0.f});
        for (int i = 0; i < 3; ++i)
            MoveMotionSystem::update(f.registry, f.navigation, f.spatial, f.hits, kDt);
        REQUIRE(f.at().x > kOrigin.x);
        CHECK(f.registry.get<VelocityComponent>(f.attacker)->vx > 0.f); // facing along the dash

        f.registry.remove<CombatantComponent>(f.attacker); // what BattleDirector's end does
        MoveMotionSystem::update(f.registry, f.navigation, f.spatial, f.hits, kDt);
        CHECK(f.at() == kOrigin);
        CHECK_FALSE(f.registry.has<DashComponent>(f.attacker));
        CHECK(f.registry.get<VelocityComponent>(f.attacker)->vx == 0.f);
        CHECK(f.hits.empty());
    }

    TEST_CASE("each move re-indexes the dasher at its collider")
    {
        Fixture f;
        f.spatial.reset(20, 20, 32.f); // a real grid: a query sees only the cells it covers
        f.spatial.insert(f.attacker, AABB{92.f, 84.f, 16.f, 16.f});
        f.dash({1.f, 0.f}, 6000.f, 300.f); // 100 px in one step: far from the old cells
        MoveMotionSystem::update(f.registry, f.navigation, f.spatial, f.hits, kDt);
        const Vec2f now = f.at();
        REQUIRE(now.x == doctest::Approx(200.f));
        bool found = false;
        f.spatial.query(AABB{now.x - 8.f, now.y - 16.f, 16.f, 16.f}, [&](EntityID id)
        {
            found = found || id == f.attacker;
            return false;
        });
        CHECK(found);
    }

    TEST_CASE("MovementSystem leaves a dashing entity alone, and it plays its dash clip once")
    {
        Fixture f;
        f.registry.get<VelocityComponent>(f.attacker)->vx = 50.f;
        f.registry.add<AnimationComponent>(f.attacker, "idle");
        f.dash({1.f, 0.f});
        f.registry.get<DashComponent>(f.attacker)->clip = "attack";

        MovementSystem::update(f.registry, f.attacker, f.navigation, VerticalMotion::Jump{}, 1.f);
        CHECK(f.at() == kOrigin);

        engine::AssetDatabase noClips{engine::EngineConfig{}}; // the attacker has no set: no jump clip
        noClips.finalize();
        const engine::AnimationSystem clips(noClips);
        const VerticalMotion::Arc arc{};
        MovementAnimationSystem::update(f.registry, clips, arc);
        auto *animation = f.registry.get<AnimationComponent>(f.attacker);
        CHECK(animation->currentAnimation == "attack");
        animation->finished = true; // a non-looping clip at its end
        animation->playing = false;
        MovementAnimationSystem::update(f.registry, clips, arc);
        CHECK(animation->finished); // not restarted

        f.registry.remove<DashComponent>(f.attacker);
        MovementAnimationSystem::update(f.registry, clips, arc);
        CHECK(animation->currentAnimation == "idle");
    }

    TEST_CASE("sweepEntry is the fraction of the move at which two boxes first touch")
    {
        const AABB a{0.f, 0.f, 10.f, 10.f};
        CHECK(MoveMotionSystem::sweepEntry(a, {20.f, 0.f}, AABB{20.f, 0.f, 10.f, 10.f}) == doctest::Approx(0.5f));
        CHECK(MoveMotionSystem::sweepEntry(a, {-20.f, 0.f}, AABB{-20.f, 0.f, 10.f, 10.f}) == doctest::Approx(0.5f));
        CHECK(MoveMotionSystem::sweepEntry(a, {5.f, 0.f}, AABB{20.f, 0.f, 10.f, 10.f}) < 0.f);  // too short
        CHECK(MoveMotionSystem::sweepEntry(a, {20.f, 0.f}, AABB{20.f, 30.f, 10.f, 10.f}) < 0.f); // off the path
        CHECK(MoveMotionSystem::sweepEntry(a, {20.f, 0.f}, AABB{5.f, 5.f, 10.f, 10.f}) == 0.f); // overlapping already
        CHECK(MoveMotionSystem::sweepEntry(a, {20.f, 0.f}, AABB{-30.f, 0.f, 10.f, 10.f}) < 0.f); // behind
    }
}

} // namespace pokemon_rpg
