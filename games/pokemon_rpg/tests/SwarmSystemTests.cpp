// Tests for swarms (docs/12_swarm): where a swarm gathers (SwarmSystem), and how
// its creatures go there (CreatureAISystem, then MovementSystem by the intent,
// as the fixed step runs them). A creature made here idles for a long time
// unless its swarm calls it, so what moves is the swarm's doing.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "pokemon_rpg/ecs/npc/SwarmSystem.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include "pokemon_rpg/ecs/npc/CreatureAISystem.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::DirectionComponent;
using engine::EntityID;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::Volume;

namespace
{
    const GameConfig kConfig{};
    const float T = kConfig.tileSize;
    constexpr float kStep = 1.f / 60.f;
    constexpr float kLongIdle = 1000.f;
    // Steps within which a called creature has set off.
    constexpr int kCallSteps = static_cast<int>(CreatureAISystem::SWARM_CALL_DELAY * 60.f) + 2;

    Vec2f tiles(float x, float y) { return {x * T, y * T}; }
    float between(Vec2f a, Vec2f b) { return std::hypot(a.x - b.x, a.y - b.y); }

    // Nothing blocks anywhere; all of it can be water, which only a flyer crosses.
    struct OpenNavigation final : INavigationQuery
    {
        bool water = false;

        bool inBounds(const AABB &) const override { return true; }
        bool isPassable(const AABB &, Traversal modes) const override { return !water || any(modes & Traversal::Flying); }
        bool isBlocked(const Volume &, EntityID) const override { return false; }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    // A swarm whose territory is centred on tile point (10, 10). Distances are
    // tiles: spread 1, spacing 0.3, and `roam` to each side.
    struct SwarmWorld
    {
        Registry registry;
        Random random;
        OpenNavigation navigation;
        EntityID swarm;

        explicit SwarmWorld(Vec2f roam = {5.f, 5.f}, std::uint32_t seed = 11) : random(seed), swarm(registry.create())
        {
            registry.add<PositionComponent>(swarm, 10.f * T, 10.f * T);
            auto &component = registry.add<SwarmComponent>(swarm);
            component.spread = T;
            component.spacing = 0.3f * T;
            component.roam = roam * T;
            component.focus = tiles(10.f, 10.f);
        }

        // What "wander" gives a creature, in the swarm and idle for long.
        EntityID creature(Vec2f position)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, position.x, position.y);
            registry.add<VelocityComponent>(id);
            registry.add<DirectionComponent>(id);
            registry.add<MovementStateComponent>(id);
            registry.add<ActorIntentComponent>(id);
            registry.add<FreeMovementComponent>(id, 60.f, 1.f);
            registry.add<WanderAIComponent>(id).stateTimer = kLongIdle;
            registry.add<SwarmMemberComponent>(id, swarm);
            return id;
        }
        EntityID leader(Vec2f position)
        {
            const EntityID id = creature(position);
            state().leader = id;
            return id;
        }
        EntityID member(Vec2f position)
        {
            const EntityID id = creature(position);
            state().members.push_back(id);
            return id;
        }

        // Gives a creature what a bird has: an elevation, a mode, and the modes it may enter.
        void bird(EntityID id, LocomotionKind mode, bool mayWalk = true, bool mayFly = true)
        {
            registry.add<ElevationComponent>(id);
            LocomotionKinds modes{mode};
            if (mayWalk)
                modes.add(LocomotionKind::OnFoot);
            if (mayFly)
                modes.add(LocomotionKind::Flying);
            registry.add<LocomotionComponent>(id, modeOf(mode), modes);
        }
        LocomotionComponent &locomotion(EntityID id) { return *registry.get<LocomotionComponent>(id); }
        LocomotionKind goal(EntityID id) { return LocomotionRules::goalOf(locomotion(id)); }
        ActorIntentComponent &intent(EntityID id) { return *registry.get<ActorIntentComponent>(id); }

        SwarmComponent &state() { return *registry.get<SwarmComponent>(swarm); }
        WanderAIComponent &ai(EntityID id) { return *registry.get<WanderAIComponent>(id); }
        Vec2f at(EntityID id)
        {
            const auto &position = *registry.get<PositionComponent>(id);
            return {position.x, position.y};
        }
        Vec2f target(EntityID id) { return {ai(id).targetX, ai(id).targetY}; }
        void walkTo(EntityID id, Vec2f to)
        {
            ai(id).state = CreatureState::Moving;
            ai(id).targetX = to.x;
            ai(id).targetY = to.y;
        }
        float outsideTerritory(Vec2f p) { return between(p, SwarmSystem::clampToTerritory(registry, swarm, p)); }

        // The Swarm stage alone.
        void focusOnly() { SwarmSystem::update(registry, kConfig, random, kStep); }

        // The Swarm and CreatureAI stages: decisions only, nobody moves and no press is cleared.
        void decide(int steps = 1)
        {
            for (int i = 0; i < steps; ++i)
            {
                focusOnly();
                CreatureAISystem::update(registry, kConfig, random, kStep);
            }
        }

        // A whole step: AIMovement and the cleared presses too.
        void step()
        {
            const VerticalMotion::Jump jump = VerticalMotion::jumpOf(kConfig.jump, T);
            const VerticalMotion::Hover hover = VerticalMotion::hoverOf(kConfig.flight, T);
            decide();
            registry.each<WanderAIComponent>([&](EntityID id, const WanderAIComponent &)
            { MovementSystem::update(registry, id, navigation, jump, hover, kStep); });
            registry.each<ActorIntentComponent>([](EntityID, ActorIntentComponent &intent)
            { intent.clearPresses(); });
        }
        void run(float seconds)
        {
            for (int i = 0; i < static_cast<int>(seconds * 60.f); ++i)
                step();
        }
    };
}

TEST_SUITE("SwarmSystem")
{
    TEST_CASE("the focus is the leader's position, or its target while it walks (D120)")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(11.f, 9.f));
        w.focusOnly();
        CHECK(w.state().focus == tiles(11.f, 9.f));

        w.walkTo(leader, tiles(12.f, 10.f));
        w.focusOnly();
        CHECK(w.state().focus == tiles(12.f, 10.f));
    }

    TEST_CASE("the focus stays where it was while the leader fights")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(11.f, 9.f));
        w.focusOnly();

        w.registry.add<CombatantComponent>(leader);
        w.registry.get<PositionComponent>(leader)->x = 13.f * T;
        w.walkTo(leader, tiles(12.f, 10.f)); // on hold in a battle
        w.focusOnly();
        CHECK(w.state().focus == tiles(11.f, 9.f));
        CHECK(w.state().leader == leader);

        w.registry.remove<CombatantComponent>(leader);
        w.focusOnly();
        CHECK(w.state().focus == tiles(12.f, 10.f));
    }

    TEST_CASE("the focus stays where it was while the leader waits in reserve, whose place is its position (D137)")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(11.f, 9.f));
        w.focusOnly();

        w.registry.add<ReserveComponent>(leader);
        w.registry.get<PositionComponent>(leader)->x = 13.f * T;
        w.walkTo(leader, tiles(12.f, 10.f)); // on hold in a battle
        w.focusOnly();
        CHECK(w.state().focus == tiles(11.f, 9.f));
        CHECK(SwarmSystem::placeOf(w.registry, leader) == tiles(13.f, 9.f));

        w.registry.remove<ReserveComponent>(leader);
        w.focusOnly();
        CHECK(w.state().focus == tiles(12.f, 10.f));
    }

    TEST_CASE("the focus never leaves the territory, even when the leader does")
    {
        SwarmWorld w({3.f, 2.f});
        w.leader(tiles(20.f, 11.f));
        w.focusOnly();
        CHECK(w.state().focus.x == doctest::Approx(13.f * T));
        CHECK(w.state().focus.y == doctest::Approx(11.f * T));
    }

    TEST_CASE("when the leader is gone the next living member leads, down to the last (D121)")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(10.f, 10.f));
        const EntityID a = w.member(tiles(10.5f, 10.f));
        const EntityID b = w.member(tiles(9.5f, 10.f));
        const EntityID c = w.member(tiles(10.f, 9.5f));
        w.walkTo(leader, tiles(12.f, 10.f)); // gone in the middle of a walk

        w.registry.destroy(leader);
        w.registry.destroy(a);
        w.focusOnly();
        CHECK(w.state().leader == b);
        CHECK(w.state().members == std::vector<EntityID>{c});
        CHECK(w.state().focus == tiles(9.5f, 10.f)); // the new leader's place

        w.registry.destroy(b);
        w.focusOnly();
        CHECK(w.state().leader == c);
        CHECK(w.state().members.empty());

        w.registry.destroy(c);
        CHECK_NOTHROW(w.focusOnly());
        CHECK(w.state().leader == NullEntity);
        CHECK(w.state().members.empty());
    }

    TEST_CASE("a leaderless swarm drops its dead, and none of them becomes a leader")
    {
        SwarmWorld w;
        const EntityID a = w.member(tiles(10.5f, 10.f));
        const EntityID b = w.member(tiles(9.5f, 10.f));
        w.registry.destroy(a);
        w.focusOnly();
        CHECK(w.state().leader == NullEntity);
        CHECK(w.state().members == std::vector<EntityID>{b});
        CHECK(w.state().focus == tiles(10.f, 10.f));
    }

    TEST_CASE("a leaderless swarm goes on to a tile near by every 6 to 10 s, in its territory (D120)")
    {
        for (std::uint32_t seed = 1; seed <= 20; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({3.f, 2.f}, seed);
            w.member(tiles(10.f, 10.f));
            w.member(tiles(10.5f, 10.f));
            w.state().focus = tiles(10.5f, 10.5f); // a tile's centre, as every later one

            int picks = 0;
            int moves = 0;
            int lastPick = 0;
            for (int step = 1; step <= 5 * 60 * 60; ++step)
            {
                const std::optional<float> restBefore = w.state().rest;
                const Vec2f before = w.state().focus;
                w.focusOnly();
                const Vec2f focus = w.state().focus;
                if (!restBefore || *w.state().rest < *restBefore)
                {
                    REQUIRE(focus == before); // it rests, from the first step on
                    continue;
                }
                ++picks;
                moves += focus == before ? 0 : 1; // the tile drawn can be the same one
                const float waited = static_cast<float>(step - lastPick) * kStep;
                lastPick = step;
                CHECK(waited >= SwarmSystem::REST_MIN - (2.f * kStep));
                CHECK(waited <= SwarmSystem::REST_MAX + (2.f * kStep));
                CHECK(std::abs(focus.x - before.x) <= (CreatureAISystem::WANDER_RADIUS_TILES * T) + 0.01f);
                CHECK(std::abs(focus.y - before.y) <= (CreatureAISystem::WANDER_RADIUS_TILES * T) + 0.01f);
                CHECK(w.outsideTerritory(focus) < 0.01f);
            }
            CHECK(picks >= 29); // 300 s
            CHECK(moves > picks / 2);
        }
    }

    TEST_CASE("a territory without a tile's centre keeps the focus inside")
    {
        SwarmWorld w({0.25f, 0.25f}); // around a corner of four tiles
        w.member(tiles(10.f, 10.f));
        w.state().rest = 0.f;
        w.focusOnly();
        CHECK(w.state().focus == tiles(10.f, 10.f));
        CHECK(*w.state().rest >= SwarmSystem::REST_MIN); // it tries again after a rest
    }

    TEST_CASE("the same seed takes a leaderless swarm to the same places")
    {
        const auto placesOf = [](std::uint32_t seed)
        {
            SwarmWorld w({5.f, 5.f}, seed);
            w.member(tiles(10.f, 10.f));
            w.member(tiles(10.5f, 10.f));
            std::vector<Vec2f> places;
            for (int second = 0; second < 120; ++second)
            {
                w.run(1.f);
                places.push_back(w.state().focus);
            }
            return places;
        };
        const std::vector<Vec2f> places = placesOf(5);
        CHECK(places == placesOf(5));
        CHECK_FALSE(places == placesOf(6));
    }

    TEST_CASE("a led swarm and one with nobody left draw nothing, and the empty one stays")
    {
        SwarmWorld led;
        led.leader(tiles(11.f, 9.f));
        led.member(tiles(10.f, 10.f));
        SwarmWorld empty; // named no leader, and has no members
        SwarmWorld gone;
        gone.registry.destroy(gone.leader(tiles(10.f, 10.f)));
        for (SwarmWorld *w : {&led, &empty, &gone})
        {
            for (int step = 0; step < 20 * 60; ++step)
                w->focusOnly();
            CHECK_FALSE(w->state().rest.has_value());
            Random untouched{11}; // SwarmWorld's seed
            CHECK(w->random.range(0, 1000000) == untouched.range(0, 1000000));
        }
        CHECK(empty.state().focus == tiles(10.f, 10.f));
        CHECK(gone.state().focus == tiles(10.f, 10.f));
        CHECK(gone.state().leader == NullEntity);
    }

    TEST_CASE("a led swarm travels as its leader does, and on foot once it lands (D124)")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(10.f, 10.f));
        const EntityID next = w.member(tiles(10.5f, 10.f));
        w.bird(leader, LocomotionKind::Flying);
        w.bird(next, LocomotionKind::OnFoot);
        w.focusOnly();
        CHECK(w.state().mode == LocomotionKind::Flying);

        REQUIRE(LocomotionRules::request(w.locomotion(leader), LocomotionKind::OnFoot, false));
        w.focusOnly();
        CHECK(w.state().mode == LocomotionKind::OnFoot); // still in the air

        w.registry.add<CombatantComponent>(leader);
        w.locomotion(leader).mode = Flying{};
        w.focusOnly();
        CHECK(w.state().mode == LocomotionKind::OnFoot); // as it was when the battle began
        w.registry.remove<CombatantComponent>(leader);
        w.focusOnly();
        CHECK(w.state().mode == LocomotionKind::Flying);

        w.registry.destroy(leader);
        w.focusOnly();
        CHECK(w.state().mode == LocomotionKind::OnFoot); // the next leader's
    }

    TEST_CASE("a leaderless swarm rolls to land or take off only when it goes on (D124)")
    {
        int picks = 0;
        int changes = 0;
        for (std::uint32_t seed = 1; seed <= 20; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({5.f, 5.f}, seed);
            w.bird(w.member(tiles(10.f, 10.f)), LocomotionKind::OnFoot, true, false); // can't fly: not asked
            w.bird(w.member(tiles(10.5f, 10.f)), LocomotionKind::Flying);
            w.focusOnly();
            REQUIRE(w.state().mode == LocomotionKind::Flying);
            for (int step = 0; step < 5 * 60 * 60; ++step)
            {
                const float rest = *w.state().rest;
                const std::optional<LocomotionKind> mode = w.state().mode;
                w.focusOnly();
                const bool changed = w.state().mode != mode;
                if (*w.state().rest > rest)
                    ++picks;
                else
                    REQUIRE_FALSE(changed);
                changes += changed ? 1 : 0;
            }
        }
        CHECK(picks >= 20 * 29);
        CHECK(changes > picks / 8); // about 1 in 4
        CHECK(changes < picks / 2);
    }

    TEST_CASE("a leaderless swarm without a member that can walk and fly has no mode")
    {
        SwarmWorld w;
        w.bird(w.member(tiles(10.f, 10.f)), LocomotionKind::OnFoot, true, false);
        w.bird(w.member(tiles(10.5f, 10.f)), LocomotionKind::Flying, false, true);
        for (int step = 0; step < 60 * 60; ++step)
            w.focusOnly();
        CHECK_FALSE(w.state().mode.has_value());
    }
}

TEST_SUITE("SwarmMembers")
{
    TEST_CASE("a member too far from the focus sets off within the delay, with no hop and no landing")
    {
        for (std::uint32_t seed = 1; seed <= 30; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({5.f, 5.f}, seed);
            w.leader(tiles(10.f, 10.f));
            const EntityID bird = w.member(tiles(13.f, 10.f));
            w.registry.add<ElevationComponent>(bird);
            LocomotionKinds both{LocomotionKind::Flying};
            both.add(LocomotionKind::OnFoot);
            w.registry.add<LocomotionComponent>(bird, Flying{}, both);

            w.decide(kCallSteps);
            CHECK(w.ai(bird).state == CreatureState::Moving);
            CHECK(between(w.target(bird), w.state().focus) <= w.state().spread + 0.01f);
            const ActorIntentComponent &intent = *w.registry.get<ActorIntentComponent>(bird);
            CHECK_FALSE(intent.jump);
            CHECK_FALSE(intent.locomotion.has_value());
            CHECK(intent.move.x < 0.f); // towards the swarm
        }
    }

    TEST_CASE("a member is left alone up to the slack beyond the spread")
    {
        SwarmWorld w;
        w.leader(tiles(10.f, 10.f));
        const EntityID inside = w.member(tiles(11.2f, 10.f));
        const EntityID outside = w.member(tiles(8.7f, 10.f));
        w.decide(kCallSteps);
        CHECK(w.ai(inside).state == CreatureState::Idle);
        CHECK(w.ai(inside).stateTimer > CreatureAISystem::SWARM_CALL_DELAY); // its own idle time still runs
        CHECK(w.ai(outside).state == CreatureState::Moving);
    }

    TEST_CASE("a member on its way turns when the swarm goes on")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(10.f, 10.f));
        const EntityID member = w.member(tiles(9.f, 10.f));
        w.walkTo(member, tiles(10.5f, 10.f));
        w.ai(member).movingElapsed = 1.f;
        w.decide();
        CHECK(w.target(member) == tiles(10.5f, 10.f)); // near enough: it keeps its target

        w.walkTo(leader, tiles(14.f, 10.f));
        w.decide();
        CHECK(w.ai(member).state == CreatureState::Moving);
        CHECK(between(w.target(member), tiles(14.f, 10.f)) <= w.state().spread + 0.01f);
        CHECK(w.ai(member).movingElapsed == doctest::Approx(kStep)); // a new walk
    }

    TEST_CASE("members keep their spacing from each other's places")
    {
        for (std::uint32_t seed = 1; seed <= 100; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({5.f, 5.f}, seed);
            w.leader(tiles(10.f, 10.f));
            const EntityID walking = w.member(tiles(8.f, 10.f));
            w.walkTo(walking, tiles(10.5f, 10.f));
            const EntityID called = w.member(tiles(13.f, 10.f));
            w.decide(kCallSteps);
            REQUIRE(w.ai(called).state == CreatureState::Moving);
            CHECK(between(w.target(called), tiles(10.f, 10.f)) >= w.state().spacing);  // the leader stands there
            CHECK(between(w.target(called), tiles(10.5f, 10.f)) >= w.state().spacing); // the other one will
        }
    }

    TEST_CASE("without enough room anywhere a member still gets a place near the focus")
    {
        SwarmWorld w;
        w.state().spacing = 3.f * T; // more than the spread holds
        w.leader(tiles(10.f, 10.f));
        const EntityID member = w.member(tiles(13.f, 10.f));
        w.decide(kCallSteps);
        REQUIRE(w.ai(member).state == CreatureState::Moving);
        CHECK(between(w.target(member), w.state().focus) <= w.state().spread + 0.01f);
    }

    TEST_CASE("no target leaves the territory")
    {
        for (std::uint32_t seed = 1; seed <= 100; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({2.f, 1.f}, seed);
            const EntityID leader = w.leader(tiles(12.f, 11.f)); // in its corner
            const EntityID member = w.member(tiles(8.f, 9.f));
            w.ai(leader).stateTimer = 0.f; // it may set off by itself in the first step
            w.decide(kCallSteps);
            if (w.ai(leader).state == CreatureState::Moving)
            {
                CHECK(w.outsideTerritory(w.target(leader)) < 0.01f);
            }
            REQUIRE(w.ai(member).state == CreatureState::Moving);
            CHECK(w.outsideTerritory(w.target(member)) < 0.01f);
        }
    }

    TEST_CASE("a leader outside the territory comes back, however far it is")
    {
        SwarmWorld w({3.f, 2.f});
        const EntityID leader = w.leader(tiles(20.f, 10.f));
        w.decide(kCallSteps);
        REQUIRE(w.ai(leader).state == CreatureState::Moving);
        CHECK(w.outsideTerritory(w.target(leader)) < 0.01f);

        w.run(17.f); // 7 tiles at 60 px/s take 15 s
        CHECK(w.outsideTerritory(w.at(leader)) <= CreatureAISystem::ARRIVE_THRESHOLD);
    }

    TEST_CASE("a scattered swarm gathers, though the walks take longer than a wanderer's")
    {
        SwarmWorld w;
        w.leader(tiles(10.f, 10.f));
        const std::vector<EntityID> members{w.member(tiles(14.f, 10.f)), w.member(tiles(6.f, 10.f)),
                                            w.member(tiles(10.f, 14.f)), w.member(tiles(8.f, 7.f))};
        w.run(12.f); // up to 5 tiles at 60 px/s: 10.7 s, after 0.4 s at most
        for (EntityID member : members)
        {
            CHECK(between(w.at(member), w.state().focus) <= w.state().spread + CreatureAISystem::ARRIVE_THRESHOLD);
        }
    }

    TEST_CASE("a fighting member is left to its battle and called back after it")
    {
        SwarmWorld w;
        w.leader(tiles(10.f, 10.f));
        const EntityID member = w.member(tiles(14.f, 10.f));
        w.registry.add<CombatantComponent>(member);
        w.decide(kCallSteps);
        CHECK(w.ai(member).state == CreatureState::Idle);
        CHECK(w.ai(member).stateTimer == kLongIdle);
        CHECK(w.registry.get<ActorIntentComponent>(member)->move == Vec2f{0.f, 0.f});

        w.registry.remove<CombatantComponent>(member);
        w.decide(kCallSteps);
        CHECK(w.ai(member).state == CreatureState::Moving);
    }

    TEST_CASE("the swarm goes on under its next leader")
    {
        SwarmWorld w;
        const EntityID first = w.leader(tiles(10.f, 10.f));
        const EntityID next = w.member(tiles(10.5f, 10.f));
        const EntityID other = w.member(tiles(9.5f, 10.f));
        w.ai(next).stateTimer = 0.f;
        w.registry.destroy(first);

        float furthest = 0.f;
        for (int second = 0; second < 60; ++second)
        {
            w.run(1.f);
            furthest = std::max(furthest, between(w.at(next), tiles(10.5f, 10.f)));
        }
        CHECK(w.state().leader == next);
        CHECK(furthest > 0.5f * T); // it wanders, and leads
        CHECK(w.outsideTerritory(w.at(next)) < 0.01f);

        // Stop the leader: the other one is with it soon after.
        w.ai(next).state = CreatureState::Idle;
        w.ai(next).stateTimer = kLongIdle;
        w.run(20.f);
        CHECK(between(w.at(other), w.at(next)) <=
              w.state().spread + (CreatureAISystem::SWARM_SLACK_TILES * T) + CreatureAISystem::ARRIVE_THRESHOLD);
    }

    TEST_CASE("the members of a leaderless swarm head for each new focus, also in flight")
    {
        for (std::uint32_t seed = 1; seed <= 10; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({5.f, 5.f}, seed);
            const std::vector<EntityID> members{w.member(tiles(10.f, 10.f)), w.member(tiles(10.5f, 10.f)),
                                                w.member(tiles(9.5f, 10.5f))};
            const float near = w.state().spread + (CreatureAISystem::SWARM_SLACK_TILES * T);
            int turned = 0; // in flight
            int sinceMove = kCallSteps;
            for (int step = 0; step < 3 * 60 * 60; ++step)
            {
                const Vec2f focus = w.state().focus;
                std::vector<bool> walking;
                std::vector<Vec2f> targets;
                for (EntityID member : members)
                {
                    walking.push_back(w.ai(member).state == CreatureState::Moving);
                    targets.push_back(w.target(member));
                }
                w.step();
                const bool moved = !(w.state().focus == focus);
                sinceMove = moved ? 0 : sinceMove + 1;
                for (std::size_t i = 0; i < members.size(); ++i)
                {
                    const Vec2f place = *SwarmSystem::placeOf(w.registry, members[i]);
                    if (sinceMove > kCallSteps)
                    {
                        CHECK(between(place, w.state().focus) <= near + CreatureAISystem::ARRIVE_THRESHOLD);
                    }
                    if (moved && walking[i] && between(targets[i], w.state().focus) > near)
                    {
                        ++turned;
                        CHECK(between(w.target(members[i]), w.state().focus) <= w.state().spread + 0.01f);
                    }
                }
            }
            CHECK(turned > 0);

            // Let it rest for longer than any walk across the territory: all arrive.
            w.state().rest = kLongIdle;
            w.run(45.f);
            for (EntityID member : members)
            {
                CHECK(between(w.at(member), w.state().focus) <= near + CreatureAISystem::ARRIVE_THRESHOLD);
            }
        }
    }

    TEST_CASE("the last member of a leaderless swarm still wanders, and doesn't lead")
    {
        SwarmWorld w;
        const EntityID gone = w.member(tiles(10.5f, 10.f));
        const EntityID last = w.member(tiles(9.5f, 10.f));
        w.registry.destroy(gone);

        float furthest = 0.f;
        for (int second = 0; second < 120; ++second)
        {
            w.run(1.f);
            furthest = std::max(furthest, between(w.at(last), tiles(9.5f, 10.f)));
            CHECK(w.outsideTerritory(w.at(last)) < 0.01f);
        }
        CHECK(w.state().leader == NullEntity);
        CHECK(w.state().members == std::vector<EntityID>{last});
        CHECK(furthest > T); // it idles for long by itself: the focus called it
    }

    TEST_CASE("members near their leader land and take off with it (D124)")
    {
        for (std::uint32_t seed = 1; seed <= 20; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({5.f, 5.f}, seed);
            const EntityID leader = w.leader(tiles(10.f, 10.f));
            const std::vector<EntityID> members{w.member(tiles(10.8f, 10.f)), w.member(tiles(9.2f, 10.f)),
                                                w.member(tiles(10.f, 10.8f))};
            w.bird(leader, LocomotionKind::Flying);
            for (EntityID member : members)
                w.bird(member, LocomotionKind::Flying);
            w.run(2.f); // up first
            REQUIRE(w.registry.get<ElevationComponent>(members[0])->hovering());

            REQUIRE(LocomotionRules::request(w.locomotion(leader), LocomotionKind::OnFoot, false));
            w.run(static_cast<float>(kCallSteps) * kStep);
            for (EntityID member : members)
                CHECK(w.goal(member) == LocomotionKind::OnFoot);
            w.run(2.f);
            for (EntityID member : members)
                CHECK(std::holds_alternative<OnFoot>(w.locomotion(member).mode));

            REQUIRE(LocomotionRules::request(w.locomotion(leader), LocomotionKind::Flying, true));
            w.run(1.5f); // one may be in a hop first
            for (EntityID member : members)
                CHECK(w.goal(member) == LocomotionKind::Flying);
        }
    }

    TEST_CASE("a member doesn't land or take off by itself (D124)")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(10.f, 10.f));
        const EntityID member = w.member(tiles(10.5f, 10.f));
        w.bird(leader, LocomotionKind::Flying);
        w.bird(member, LocomotionKind::Flying);
        w.ai(member).stateTimer = 0.f; // the member wanders, the leader stands
        for (int step = 0; step < 3 * 60 * 60; ++step)
        {
            w.step();
            REQUIRE(w.goal(member) == LocomotionKind::Flying);
        }
    }

    TEST_CASE("a member that can't travel as its swarm does stays as it is, and isn't hurried")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(10.f, 10.f));
        const EntityID walker = w.member(tiles(10.5f, 10.f));
        w.bird(leader, LocomotionKind::Flying);
        w.bird(walker, LocomotionKind::OnFoot, true, false);
        w.decide(kCallSteps);
        CHECK_FALSE(w.intent(walker).locomotion.has_value());
        CHECK(w.ai(walker).state == CreatureState::Idle);
        CHECK(w.ai(walker).stateTimer > CreatureAISystem::SWARM_CALL_DELAY);
    }

    TEST_CASE("over water a member stays up, and lands once it can")
    {
        SwarmWorld w;
        const EntityID leader = w.leader(tiles(10.f, 10.f));
        const EntityID member = w.member(tiles(10.5f, 10.f));
        w.bird(leader, LocomotionKind::OnFoot);
        w.bird(member, LocomotionKind::Flying);
        w.navigation.water = true;
        w.run(10.f);
        CHECK(w.goal(member) == LocomotionKind::Flying);

        w.navigation.water = false;
        w.run(2.f);
        CHECK(std::holds_alternative<OnFoot>(w.locomotion(member).mode));
    }

    TEST_CASE("a called member takes off as it sets off, and lands only where its swarm is")
    {
        SwarmWorld up;
        up.bird(up.leader(tiles(10.f, 10.f)), LocomotionKind::Flying);
        const EntityID walker = up.member(tiles(13.f, 10.f));
        up.bird(walker, LocomotionKind::OnFoot);
        up.decide(kCallSteps);
        CHECK(up.ai(walker).state == CreatureState::Moving);
        CHECK(up.intent(walker).locomotion == LocomotionKind::Flying);

        SwarmWorld down;
        down.bird(down.leader(tiles(10.f, 10.f)), LocomotionKind::OnFoot);
        const EntityID flyer = down.member(tiles(13.f, 10.f));
        down.bird(flyer, LocomotionKind::Flying);
        const float near = down.state().spread + (CreatureAISystem::SWARM_SLACK_TILES * T);
        for (int step = 0; step < 15 * 60; ++step) // at most 4 tiles: 8.6 s
        {
            down.step();
            if (down.goal(flyer) == LocomotionKind::OnFoot)
            {
                REQUIRE(between(down.at(flyer), down.state().focus) <= near + CreatureAISystem::ARRIVE_THRESHOLD);
            }
        }
        CHECK(std::holds_alternative<OnFoot>(down.locomotion(flyer).mode));
    }

    TEST_CASE("the birds of a leaderless swarm take its mode")
    {
        SwarmWorld w;
        const EntityID a = w.member(tiles(10.5f, 10.f));
        const EntityID b = w.member(tiles(9.5f, 10.f));
        w.bird(a, LocomotionKind::Flying);
        w.bird(b, LocomotionKind::OnFoot);
        w.run(1.f);
        CHECK(w.goal(b) == LocomotionKind::Flying); // as the first one, from the start

        w.state().mode = LocomotionKind::OnFoot; // as rolled
        w.run(2.f);
        CHECK(std::holds_alternative<OnFoot>(w.locomotion(a).mode));
        CHECK(std::holds_alternative<OnFoot>(w.locomotion(b).mode));
    }

    // The random draws of a wanderer without a swarm, as they were before swarms.
    TEST_CASE("a creature without a swarm draws what it always did")
    {
        for (std::uint32_t seed = 1; seed <= 50; ++seed)
        {
            CAPTURE(seed);
            SwarmWorld w({5.f, 5.f}, seed);
            const EntityID loner = w.creature(tiles(5.5f, 5.5f));
            w.registry.remove<SwarmMemberComponent>(loner);
            w.ai(loner).stateTimer = 0.f;
            w.decide();

            Random expected{seed};
            if (expected.chance(CreatureAISystem::JUMP_CHANCE_DENOMINATOR))
            {
                CHECK(w.ai(loner).state == CreatureState::Idle); // no elevation: it can't hop
            }
            else
            {
                const int dx = expected.range(-2, 2);
                const int dy = expected.range(-2, 2);
                CHECK(w.target(loner) == tiles(5.5f + static_cast<float>(dx), 5.5f + static_cast<float>(dy)));
                CHECK(w.ai(loner).state == CreatureState::Moving);
                CHECK_FALSE(w.ai(loner).giveUpAfter.has_value());
            }
            CHECK(w.random.range(0, 1000000) == expected.range(0, 1000000)); // not one draw more
        }
    }
}

} // namespace pokemon_rpg
