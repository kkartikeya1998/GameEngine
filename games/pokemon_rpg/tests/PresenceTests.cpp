// Tests for Presence (pokemon_rpg/ecs/presence/Presence.h, docs/14_trainer_battle
// T02, D148): what one who is away keeps, what no longer finds it, and where
// and how it comes back. On an open map of 64 px tiles with the session's own
// navigation and index. A whole step with one who is away: SessionScheduleTests;
// that it isn't drawn: GameplayRendererTests and BattleHudRendererTests; who fights: SwarmQueryTests.
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "TestEvents.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "engine/physics/Boxes.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/animation/FloatingTextSystem.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractionSystem.h"
#include "pokemon_rpg/ecs/interaction/WarpComponent.h"
#include "pokemon_rpg/ecs/interaction/WarpSystem.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeSystem.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmSystem.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/presence/AwayComponent.h"
#include "pokemon_rpg/ecs/presence/Presence.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::Color;
using engine::EntityID;
using engine::EventBus;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
namespace Boxes = engine::Boxes;

namespace
{
    constexpr float T = 64.f;

    struct Fixture
    {
        Map map{20, 20, T};
        Registry registry;
        SpatialIndex spatial;
        SessionNavigation navigation{map, registry, spatial};

        Fixture() { SessionSpatial::rebuild(spatial, registry, map); } // sizes the grid

        // With a solid 16 x 16 box whose bottom centre is (x, y), indexed there.
        EntityID creature(float x, float y)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
            SessionSpatial::reindex(spatial, registry, id, T);
            return id;
        }

        void move(EntityID id, float x, float y)
        {
            *registry.get<PositionComponent>(id) = PositionComponent{x, y};
            SessionSpatial::reindex(spatial, registry, id, T);
        }

        bool leave(EntityID id) { return Presence::leave(registry, spatial, id); }
        bool comeBack(EntityID id, float maxDistance = T)
        {
            return Presence::comeBack(registry, spatial, navigation, id, maxDistance);
        }

        Vec2f at(EntityID id) const
        {
            const auto *position = registry.get<PositionComponent>(id);
            REQUIRE(position != nullptr);
            return {position->x, position->y};
        }

        // Whether a box as the creatures', at (x, y), is in somebody's way.
        bool blocked(float x, float y) const
        {
            return navigation.isBlocked(Boxes::volumeOf(CollisionComponent{0.f, 0.f, 16.f, 16.f}, x, y),
                                        NullEntity);
        }
    };
}

TEST_SUITE("Presence")
{
    TEST_CASE("one who leaves has no position and isn't in the index, keeps everything else, and comes back as it was")
    {
        Fixture f;
        const EntityID swarm = f.registry.create();
        const EntityID id = f.creature(200.f, 300.f);
        f.registry.add<CreatureComponent>(id).level = 7;
        f.registry.add<HealthComponent>(id, 4, 19);
        f.registry.add<SwarmMemberComponent>(id, SwarmMemberComponent{swarm});
        WanderAIComponent &ai = f.registry.add<WanderAIComponent>(id);
        ai.state = CreatureState::Moving;
        ai.targetX = 500.f;
        REQUIRE(f.spatial.contains(id));

        CHECK(f.leave(id));
        CHECK(f.registry.alive(id));
        CHECK_FALSE(f.registry.has<PositionComponent>(id));
        CHECK_FALSE(f.spatial.contains(id));
        REQUIRE(f.registry.has<AwayComponent>(id));
        SessionSpatial::rebuild(f.spatial, f.registry, f.map); // the next fixed step
        CHECK_FALSE(f.spatial.contains(id));
        CHECK(f.registry.get<CreatureComponent>(id)->level == 7);
        CHECK(f.registry.get<HealthComponent>(id)->currentHP == 4);
        CHECK(f.registry.get<SwarmMemberComponent>(id)->swarm == swarm);

        CHECK(f.comeBack(id));
        CHECK_FALSE(f.registry.has<AwayComponent>(id));
        CHECK(f.spatial.contains(id));
        CHECK(f.at(id) == Vec2f{200.f, 300.f});
        CHECK(f.registry.get<CreatureComponent>(id)->level == 7);
        CHECK(f.registry.get<HealthComponent>(id)->currentHP == 4);
        CHECK(f.registry.get<SwarmMemberComponent>(id)->swarm == swarm);
        CHECK(f.registry.get<WanderAIComponent>(id)->state == CreatureState::Moving);
        CHECK(f.registry.get<WanderAIComponent>(id)->targetX == 500.f);
    }

    TEST_CASE("leaving twice, coming back without leaving, and either of a dead one do nothing")
    {
        Fixture f;
        const EntityID id = f.creature(200.f, 300.f);
        CHECK_FALSE(f.comeBack(id)); // never left
        CHECK(f.at(id) == Vec2f{200.f, 300.f});

        CHECK(f.leave(id));
        CHECK_FALSE(f.leave(id));
        REQUIRE(f.registry.has<AwayComponent>(id));
        CHECK(f.registry.get<AwayComponent>(id)->position.x == 200.f);
        CHECK(f.comeBack(id));
        f.move(id, 400.f, 300.f);
        CHECK_FALSE(f.comeBack(id)); // back already: it stays where it went
        CHECK(f.at(id) == Vec2f{400.f, 300.f});

        CHECK(f.leave(id));
        f.registry.destroy(id);
        CHECK_FALSE(f.comeBack(id));
        CHECK_FALSE(f.leave(id));
        CHECK_FALSE(f.spatial.contains(id));
        CHECK_FALSE(f.leave(NullEntity));
        CHECK_FALSE(f.comeBack(NullEntity));
        CHECK(f.registry.collect<PositionComponent>().empty());
    }

    TEST_CASE("one who is away blocks nobody, from the moment it leaves to the moment it is back")
    {
        Fixture f;
        const EntityID id = f.creature(200.f, 300.f);
        CHECK(f.blocked(205.f, 300.f));
        f.leave(id); // no rebuild of the index in between
        CHECK_FALSE(f.blocked(205.f, 300.f));
        f.comeBack(id);
        CHECK(f.blocked(205.f, 300.f));
    }

    TEST_CASE("nothing of one who is away is pressed or entered - back, its triggers wait until the player has been away")
    {
        Fixture f;
        EventBus events;
        std::vector<std::string> warps;
        const EntityID player = f.creature(600.f, 600.f);
        f.registry.add<ActorIntentComponent>(player);
        const EntityID owner = f.creature(200.f, 300.f);
        f.registry.get<CollisionComponent>(owner)->solid = false; // as a touch trigger and a warp are
        InteractableComponent &interactable = f.registry.add<InteractableComponent>(owner);
        interactable.options.push_back({"press", "", InteractableComponent::Trigger::Press, {}, 0.f});
        interactable.options.push_back({"touch", "", InteractableComponent::Trigger::Touch, {}, 0.f});
        interactable.options.push_back({"near", "", InteractableComponent::Trigger::Proximity, {}, T});
        f.registry.add<WarpComponent>(owner, "scene", "spawn");

        // One step of everything the player can set off; what was.
        const auto setOff = [&]
        {
            warps.clear();
            InteractionSystem::update(f.registry, f.spatial, player, events);
            InteractionSystem::updateTouch(f.registry, player, events);
            InteractionSystem::updateProximity(f.registry, player, events);
            WarpSystem::update(f.registry, player, false,
                               [&](const std::string &scene, const std::string &) { warps.push_back(scene); });
            std::vector<std::string> out;
            for (const InteractionRequested &request : TestEvents::drain<InteractionRequested>(events))
                for (const InteractionCandidate &candidate : request.candidates)
                    out.push_back(candidate.interactionId);
            out.insert(out.end(), warps.begin(), warps.end());
            return out;
        };
        using Names = std::vector<std::string>;

        CHECK(setOff().empty()); // far off: armed
        f.leave(owner);
        f.move(player, 200.f, 300.f); // where its owner stood
        f.registry.get<ActorIntentComponent>(player)->interact = true;
        CHECK(setOff().empty());

        f.comeBack(owner);
        CHECK(f.at(owner) == Vec2f{200.f, 300.f}); // not solid: the player is in nobody's way
        CHECK(setOff() == Names{"press"});         // a press works at once
        f.registry.get<ActorIntentComponent>(player)->interact = false;
        CHECK(setOff().empty());

        f.move(player, 600.f, 600.f);
        CHECK(setOff().empty());
        f.move(player, 200.f, 300.f);
        CHECK(setOff() == Names{"touch", "near", "scene"});
    }

    TEST_CASE("one whose place is taken comes back beside whoever stands there, and is indexed there")
    {
        Fixture f;
        const EntityID id = f.creature(200.f, 300.f);
        const EntityID other = f.creature(600.f, 600.f);
        f.leave(id);
        f.move(other, 204.f, 300.f); // its box: x 196-212, y 284-300

        CHECK(f.comeBack(id));
        // Out of it: 12 px left, 16 px up or down, 20 px right. The shortest wins.
        CHECK(f.at(id) == Vec2f{188.f, 300.f});
        CHECK(f.at(other) == Vec2f{204.f, 300.f});
        f.leave(other);
        CHECK(f.blocked(176.f, 300.f)); // x 168-184 overlaps its new box 180-196, not its old one
    }

    TEST_CASE("two who come back to one place see each other")
    {
        Fixture f;
        const EntityID first = f.creature(200.f, 300.f);
        f.leave(first);
        const EntityID second = f.creature(200.f, 300.f);
        f.leave(second);

        CHECK(f.comeBack(first));
        CHECK(f.comeBack(second)); // the index wasn't rebuilt in between
        CHECK(f.at(first) == Vec2f{200.f, 300.f});
        CHECK(f.at(second) == Vec2f{200.f, 284.f}); // 16 px each way: up is the first found
    }

    TEST_CASE("without a free spot near enough it is back where it was all the same")
    {
        Fixture f;
        const EntityID id = f.creature(200.f, 300.f);
        f.leave(id);
        f.creature(200.f, 300.f);
        CHECK(f.comeBack(id, 4.f)); // 16 px would do
        CHECK(f.at(id) == Vec2f{200.f, 300.f});
        CHECK(f.spatial.contains(id));
    }

    TEST_CASE("a flyer comes back over a low top, a walker beside it")
    {
        Fixture f;
        const EntityID rock = f.creature(200.f, 300.f);
        f.registry.get<CollisionComponent>(rock)->sizeZ = 30.f;
        const EntityID flyer = f.creature(200.f, 300.f);
        f.registry.add<ElevationComponent>(flyer).z = 40.f;
        const EntityID walker = f.creature(200.f, 300.f);
        f.registry.add<ElevationComponent>(walker);

        f.leave(walker);
        f.leave(flyer);
        f.comeBack(flyer);
        CHECK(f.at(flyer) == Vec2f{200.f, 300.f});
        CHECK(f.registry.get<ElevationComponent>(flyer)->z == 40.f);
        f.comeBack(walker);
        CHECK(f.at(walker) == Vec2f{200.f, 284.f});
    }

    TEST_CASE("one who is away stays in its swarm: a leader keeps the lead and its members their focus")
    {
        Fixture f;
        GameConfig config;
        config.tileSize = T;
        Random random{1};
        const EntityID leader = f.creature(320.f, 300.f);
        const EntityID member = f.creature(400.f, 300.f);
        const EntityID swarm = f.registry.create();
        f.registry.add<PositionComponent>(swarm, 320.f, 300.f);
        SwarmComponent flock;
        flock.leader = leader;
        flock.members = {member};
        flock.roam = {500.f, 500.f};
        f.registry.add<SwarmComponent>(swarm, flock);
        f.registry.add<SwarmMemberComponent>(leader, SwarmMemberComponent{swarm});
        f.registry.add<SwarmMemberComponent>(member, SwarmMemberComponent{swarm});
        const auto step = [&] { SwarmSystem::update(f.registry, config, random, 1.f / 60.f); };
        const auto state = [&]() -> const SwarmComponent & { return *f.registry.get<SwarmComponent>(swarm); };
        step();
        REQUIRE(state().focus == Vec2f{320.f, 300.f});

        f.leave(leader);
        f.leave(member);
        for (int i = 0; i < 60; ++i)
            step();
        CHECK(state().leader == leader);
        CHECK(state().members == std::vector<EntityID>{member});
        CHECK(state().focus == Vec2f{320.f, 300.f});
        CHECK_FALSE(SwarmSystem::placeOf(f.registry, leader).has_value());

        f.comeBack(leader);
        f.comeBack(member);
        f.move(leader, 350.f, 300.f);
        step();
        CHECK(state().leader == leader);
        CHECK(state().members == std::vector<EntityID>{member});
        CHECK(state().focus == Vec2f{350.f, 300.f}); // it leads on
    }

    TEST_CASE("the \"!\" over one who leaves goes with it - its popup finishes where it was, as over a fainted one")
    {
        Fixture f;
        const EntityID id = f.creature(200.f, 300.f);
        const EntityID other = f.creature(400.f, 300.f);
        const Vec2f above{0.f, -32.f};
        const EntityID mark =
            FloatingTextSystem::spawnMarker(f.registry, id, f.at(id), above, "!", Color::White, 1.f);
        const EntityID popup = FloatingTextSystem::spawn(f.registry, id, f.at(id), above, "-12", Color::White);
        const EntityID others =
            FloatingTextSystem::spawnMarker(f.registry, other, f.at(other), above, "!", Color::White, 1.f);

        f.leave(id);
        CHECK_FALSE(f.registry.alive(mark));
        CHECK(f.registry.alive(others));
        REQUIRE(f.registry.alive(popup));

        LifetimeSystem::update(f.registry, 0.5f);
        FloatingTextSystem::update(f.registry);
        CHECK(f.at(popup).x == 200.f);
        CHECK(f.at(popup).y == doctest::Approx(268.f - 0.5f * FloatingTextSystem::kPopupRiseSpeed));
        LifetimeSystem::update(f.registry, FloatingTextSystem::kPopupSeconds);
        CHECK_FALSE(f.registry.alive(popup));
    }
}

} // namespace pokemon_rpg
