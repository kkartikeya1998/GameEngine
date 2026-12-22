// Tests for ConeSystem (pokemon_rpg/ecs/battle/ConeSystem.h): the jet that comes out of
// its user and stays with it. It goes 200 px far at 1200 px/s (20 a step, all the way
// in 10), is 100 wide there and 24 high, and blows for 30 steps. The user stands at
// (400, 400) with a footprint of 16 x 8, so a jet to the right starts at x = 408.
#include <doctest/doctest.h>

#include <optional>
#include <vector>

#include "MoveAreaFixture.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/battle/ConeSystem.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::PositionComponent;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::kUnbounded;

namespace
{
    struct Fixture : MoveAreaFixture
    {
        void blow(Vec2f dir = {1.f, 0.f}, std::optional<Vec2f> aim = std::nullopt, float windup = 0.f)
        {
            ConeState state;
            state.dir = dir;
            state.aim = aim;
            state.windup = windup;
            state.shape = ConeShape{200.f, 100.f, 1200.f, 29.5f * kDt, 24.f};
            start(state);
        }
        void step(int steps = 1)
        {
            for (int i = 0; i < steps; ++i)
                ConeSystem::update(registry, navigation, spatial, hits, kDt);
        }
        std::vector<EntityID> jets() { return registry.collect<ConeComponent>(); }
        std::vector<EntityID> ends() { return registry.collect<ConeEndComponent>(); }
        void move(EntityID id, Vec2f by)
        {
            auto *pos = registry.get<PositionComponent>(id);
            *pos = PositionComponent{pos->x + by.x, pos->y + by.y};
        }
    };
}

TEST_SUITE("Cone")
{
    TEST_CASE("after the windup it blows for its duration, its user busy, then leaves its end and its user is free")
    {
        Fixture f;
        f.blow({1.f, 0.f}, std::nullopt, 2.5f * Fixture::kDt);
        f.step(2);
        CHECK(ActorAction::isWindingUp(&f.action(f.user)));
        CHECK(f.jets().empty());
        f.step();
        REQUIRE(f.jets().size() == 1);
        CHECK_FALSE(ActorAction::isWindingUp(&f.action(f.user))); // the cast's art lets go
        CHECK(ActorAction::usingMove(&f.action(f.user)) != nullptr);
        CHECK(f.at(f.jets()[0]) == Vec2f{408.f, 400.f});
        f.step(28);
        CHECK(f.jets().size() == 1);
        f.step();
        CHECK(f.jets().empty());
        REQUIRE(f.ends().size() == 1);
        CHECK(f.at(f.ends()[0]) == Vec2f{408.f, 400.f});
        CHECK(ActorAction::usingMove(&f.action(f.user)) == nullptr);
    }

    TEST_CASE("it hits every opponent in it once, the near ones first, and nobody beside or behind it")
    {
        Fixture f;
        const EntityID near = f.fighter({450.f, 400.f});
        const EntityID far = f.fighter({590.f, 430.f});
        const EntityID beside = f.fighter({450.f, 430.f});
        const EntityID behind = f.fighter({370.f, 400.f});
        const EntityID friendly = f.fighter({500.f, 400.f}, BattleSide::Player);
        f.blow();
        f.step(3);
        CHECK(f.wasHit(near));
        CHECK_FALSE(f.wasHit(far));
        f.step(30);
        CHECK(f.wasHit(far));
        CHECK(f.hits.size() == 2);
        CHECK_FALSE(f.wasHit(beside));
        CHECK_FALSE(f.wasHit(behind));
        CHECK_FALSE(f.wasHit(friendly));
    }

    TEST_CASE("an opponent's jet hits the player's side")
    {
        Fixture f;
        f.registry.get<CombatantComponent>(f.user)->side = BattleSide::Opponent;
        const EntityID player = f.fighter({450.f, 400.f}, BattleSide::Player);
        f.blow();
        f.step(3);
        REQUIRE(f.hits.size() == 1);
        CHECK(f.hits[0].target == player);
    }

    TEST_CASE("it goes with its user and turns to the aim, which the user faces")
    {
        Fixture f;
        f.blow({1.f, 0.f}, Vec2f{700.f, 400.f});
        f.step();
        f.move(f.user, {300.f, -300.f}); // right above the aim
        f.registry.get<ElevationComponent>(f.user)->z = 5.f;
        f.step();
        const auto *jet = f.registry.get<ConeComponent>(f.jets()[0]);
        CHECK(jet->dir.x == doctest::Approx(0.f));
        CHECK(jet->dir.y == doctest::Approx(1.f));
        CHECK(jet->z == 5.f);
        CHECK(f.at(f.jets()[0]).x == doctest::Approx(700.f));
        CHECK(f.at(f.jets()[0]).y == doctest::Approx(104.f));
        CHECK(f.registry.get<VelocityComponent>(f.user)->vy > 0.f);
    }

    TEST_CASE("an aim nearer than the range moves out to it when the jet starts: its user doesn't walk past it")
    {
        Fixture f;
        f.blow({1.f, 0.f}, Vec2f{420.f, 400.f});
        f.step();
        f.move(f.user, {50.f, 0.f});
        f.step();
        CHECK(f.registry.get<ConeComponent>(f.jets()[0])->dir.x == doctest::Approx(1.f));
    }

    TEST_CASE("one that has jumped over it isn't hit - a hoverer is")
    {
        Fixture f;
        const EntityID over = f.fighter({450.f, 400.f});
        const EntityID hovering = f.fighter({500.f, 400.f});
        f.registry.get<ElevationComponent>(over)->z = 24.f;
        f.registry.get<ElevationComponent>(hovering)->z = 10.f;
        f.blow();
        f.step(30);
        CHECK_FALSE(f.wasHit(over));
        CHECK(f.wasHit(hovering));
    }

    TEST_CASE("a prop as high as it protects whoever is behind it, until the user walks around it")
    {
        Fixture f;
        f.box({450.f, 400.f}, 10.f, 30.f, kUnbounded);
        const EntityID behind = f.fighter({590.f, 400.f});
        f.blow({1.f, 0.f}, Vec2f{600.f, 400.f});
        f.step(15);
        CHECK(f.hits.empty());
        f.move(f.user, {190.f, -60.f}); // above the target
        f.step();
        CHECK(f.wasHit(behind));

        Fixture low;
        low.box({450.f, 400.f}, 10.f, 30.f, 10.f);
        const EntityID target = low.fighter({500.f, 400.f});
        low.blow();
        low.step(15);
        CHECK(low.wasHit(target));
    }

    TEST_CASE("a hit on its user, or the battle's end, ends it - it leaves its end only if it had come all the way out")
    {
        for (const bool out : {true, false})
            for (const bool hit : {true, false})
                for (const bool frozen : {true, false})
                {
                    CAPTURE(out);
                    CAPTURE(hit);
                    CAPTURE(frozen);
                    Fixture f;
                    f.blow();
                    f.step(out ? 11 : 3);
                    ConeSystem::endAbandoned(f.registry);
                    REQUIRE(f.jets().size() == 1);
                    const EntityID late = f.fighter({450.f, 400.f});
                    if (hit)
                        (void)ActorAction::hurt(f.action(f.user), 0.2f);
                    else
                    {
                        (void)ActorAction::interrupt(f.action(f.user), InterruptReason::BattleEnded);
                        f.registry.remove<CombatantComponent>(f.user);
                    }
                    if (frozen)
                        ConeSystem::endAbandoned(f.registry);
                    else
                        f.step();
                    CHECK(f.jets().empty());
                    CHECK(f.ends().size() == (out ? 1 : 0));
                    CHECK_FALSE(f.wasHit(late));
                    CHECK(ActorAction::isHurt(&f.action(f.user)) == hit); // it doesn't free a hurt user
                }
    }
}

} // namespace pokemon_rpg
