// Tests for an opponent's choice among its moves (D168–D170): what AIMoves makes of each
// motion, and what BattleAISystem does with it. Where it matters the real move systems run
// the attack, so "in reach" here means that it hits. The player is MoveAreaFixture's user,
// at (400, 400) on an open map of 20 x 20 tiles of 64 px. One opponent with a Tackle and the
// turns: BattleAISystemTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "MoveAreaFixture.h"
#include "engine/math/Rect.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/domain/battle/AIMoves.h"
#include "pokemon_rpg/domain/battle/MoveRunner.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAISystem.h"
#include "pokemon_rpg/ecs/battle/BurstSystem.h"
#include "pokemon_rpg/ecs/battle/ConeSystem.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/ProjectileSystem.h"
#include "pokemon_rpg/ecs/battle/WaveSystem.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Random;
using engine::Vec2f;
using engine::VelocityComponent;
using engine::kUnbounded;

namespace
{
    constexpr float kTile = 64.f;

    // The shipped moves' numbers, roughly.
    DashMotion dash()
    {
        DashMotion m;
        m.range = 1.f;
        m.speed = 14.f;
        m.reach = 0.25f;
        m.windup = 0.35f;
        return m;
    }
    WaveMotion wave()
    {
        WaveMotion m;
        m.range = 2.75f;
        m.speed = 4.5f;
        m.width = 1.3f;
        m.depth = 0.25f;
        m.height = 0.15f;
        m.windup = 0.42f;
        return m;
    }
    ProjectileMotion projectile()
    {
        ProjectileMotion m;
        m.range = 2.5f;
        m.speed = 5.f;
        m.size = 0.25f;
        m.height = 0.25f;
        m.windup = 0.42f;
        return m;
    }
    BurstMotion burstAround()
    {
        BurstMotion m;
        m.radius = 0.93f;
        m.radiusY = 0.3f;
        m.height = 0.3f;
        m.delay = 0.12f;
        m.grow = 0.36f;
        m.windup = 0.48f;
        return m;
    }
    BurstMotion burstAt()
    {
        BurstMotion m;
        m.radius = 0.55f;
        m.radiusY = 0.22f;
        m.range = 2.5f;
        m.height = 0.3f;
        m.groundOnly = true; // as Whirlpool (D178)
        m.delay = 0.35f;
        m.windup = 0.42f;
        return m;
    }
    ConeMotion cone()
    {
        ConeMotion m;
        m.range = 1.8f;
        m.width = 0.9f;
        m.speed = 10.f;
        m.duration = 0.72f;
        m.height = 0.375f;
        m.windup = 0.48f;
        return m;
    }

    struct Fixture : MoveAreaFixture
    {
        explicit Fixture(std::uint32_t seed = 1) : random(seed) {}

        Random random;
        FloatRect limits{{0.f, 0.f}, {1280.f, 1280.f}};
        MoveRunner runner = MoveRunner::withBuiltinMotions();
        BattleAISystem::Tuning tuning{1, 96.f, 128.f, {1.f, 1.5f}};

        EntityID opponent(Vec2f at, std::vector<AIMove> moves)
        {
            const EntityID id = fighter(at);
            registry.add<ActorIntentComponent>(id);
            BattleAIComponent ai;
            ai.moves = std::move(moves);
            registry.add<BattleAIComponent>(id, std::move(ai));
            return id;
        }
        EntityID opponent(Vec2f at, const MoveMotion &motion)
        {
            return opponent(at, std::vector<AIMove>{*AIMoves::of(motion, 0, kTile)});
        }

        BattleAIComponent &ai(EntityID id) { return *registry.get<BattleAIComponent>(id); }
        ActorIntentComponent &intent(EntityID id) { return *registry.get<ActorIntentComponent>(id); }
        std::optional<AttackRequest> think(EntityID id)
        {
            BattleAISystem::update(registry, navigation, spatial, user, tuning, random, kDt);
            const std::optional<AttackRequest> attack = intent(id).attack;
            intent(id).attack.reset();
            return attack;
        }

        // Uses `motion` as BattleDirector would and plays it out, the player walking at its
        // velocity meanwhile. Whether the player was hit.
        bool playOut(EntityID id, const MoveMotion &motion, Vec2f aim)
        {
            const auto *handler = runner.find(motion);
            REQUIRE(handler != nullptr);
            const std::optional<MotionState> state = (*handler)(motion, MoveStart{id, {}, aim, kTile}, registry);
            REQUIRE(state.has_value());
            REQUIRE(ActorAction::start(action(id), UsingMove{{}, "attack", *state}));
            hits.clear();
            for (int i = 0; i < 120; ++i)
            {
                auto *pos = registry.get<PositionComponent>(user);
                const auto *velocity = registry.get<VelocityComponent>(user);
                pos->x += velocity->vx * kDt;
                pos->y += velocity->vy * kDt;
                MoveMotionSystem::update(registry, navigation, spatial, hits, kDt);
                WaveSystem::update(registry, limits, hits, kDt);
                ProjectileSystem::update(registry, navigation, spatial, limits, hits, kDt);
                BurstSystem::update(registry, navigation, spatial, limits, hits, kDt);
                ConeSystem::update(registry, navigation, spatial, hits, kDt);
            }
            return wasHit(user);
        }
    };
}

TEST_SUITE("AIMoves")
{
    TEST_CASE("each motion gives its reach, size, height and timing in world px, with its slot")
    {
        const AIMove d = *AIMoves::of(dash(), 2, kTile);
        CHECK(d.kind == AIMove::Kind::Dash);
        CHECK(d.slot == 2);
        CHECK(d.range == doctest::Approx(64.f));

        const AIMove w = *AIMoves::of(wave(), 0, kTile);
        CHECK(w.kind == AIMove::Kind::Wave);
        CHECK(w.range == doctest::Approx(176.f));
        CHECK(w.size == doctest::Approx(83.2f));
        CHECK(w.depth == doctest::Approx(16.f));
        CHECK(w.speed == doctest::Approx(288.f));

        const AIMove p = *AIMoves::of(projectile(), 0, kTile);
        CHECK(p.kind == AIMove::Kind::Projectile);
        CHECK(p.range == doctest::Approx(160.f));
        CHECK(p.size == doctest::Approx(16.f));
        CHECK(p.bottom == doctest::Approx(8.f));
        CHECK(p.top == doctest::Approx(24.f));
        CHECK(p.delay == doctest::Approx(0.42f));
        CHECK(p.speed == doctest::Approx(320.f));

        const AIMove at = *AIMoves::of(burstAt(), 0, kTile);
        CHECK(at.kind == AIMove::Kind::BurstAt);
        CHECK(at.range == doctest::Approx(160.f));
        CHECK(at.delay == doctest::Approx(0.77f)); // until it hits
        CHECK(at.speed == 0.f);
        CHECK(at.top == doctest::Approx(19.2f));
        CHECK(at.bottom == doctest::Approx(18.2f)); // only what is as high as it is in its way

        const AIMove around = *AIMoves::of(burstAround(), 0, kTile);
        CHECK(around.kind == AIMove::Kind::BurstAround);
        CHECK(around.radii.x == doctest::Approx(59.52f));
        CHECK(around.radii.y == doctest::Approx(19.2f));

        const AIMove c = *AIMoves::of(cone(), 0, kTile);
        CHECK(c.kind == AIMove::Kind::Cone);
        CHECK(c.range == doctest::Approx(115.2f));

        struct Unknown : MoveMotion {};
        CHECK_FALSE(AIMoves::of(Unknown{}, 0, kTile).has_value());
    }

    TEST_CASE("an opponent attacks only from where its move hits a player who stands still")
    {
        const std::vector<std::pair<std::string, std::shared_ptr<MoveMotion>>> motions{
            {"dash", std::make_shared<DashMotion>(dash())},
            {"wave", std::make_shared<WaveMotion>(wave())},
            {"projectile", std::make_shared<ProjectileMotion>(projectile())},
            {"burst around", std::make_shared<BurstMotion>(burstAround())},
            {"burst at", std::make_shared<BurstMotion>(burstAt())},
            {"cone", std::make_shared<ConeMotion>(cone())}};
        for (const auto &[name, motion] : motions)
        {
            CAPTURE(name);
            int attacks = 0;
            int walks = 0;
            for (int direction = 0; direction < 16; ++direction)
            {
                const float angle = static_cast<float>(direction) * std::numbers::pi_v<float> / 8.f;
                for (float distance = 20.f; distance <= 300.f; distance += 10.f)
                {
                    CAPTURE(angle);
                    CAPTURE(distance);
                    Fixture f;
                    const EntityID wild = f.opponent(
                        {400.f + std::cos(angle) * distance, 400.f + std::sin(angle) * distance}, *motion);
                    const std::optional<AttackRequest> attack = f.think(wild);
                    if (!attack)
                    {
                        ++walks;
                        CHECK(f.intent(wild).move != Vec2f{0.f, 0.f});
                        continue;
                    }
                    ++attacks;
                    CHECK(f.intent(wild).move == Vec2f{0.f, 0.f});
                    CHECK(f.playOut(wild, *motion, attack->aim));
                }
            }
            CHECK(attacks >= 10);
            CHECK(walks >= 10);
        }
    }

    TEST_CASE("a move that is groundOnly misses a player just off the ground, one that isn't hits them (D178)")
    {
        for (const bool groundOnly : {true, false})
        {
            CAPTURE(groundOnly);
            Fixture f;
            BurstMotion motion = burstAt();
            motion.groundOnly = groundOnly;
            const EntityID wild = f.opponent({470.f, 400.f}, motion);
            f.registry.get<ElevationComponent>(f.user)->z = 5.f;
            CHECK(f.playOut(wild, motion, {400.f, 400.f}) == !groundOnly);
        }
    }

    TEST_CASE("it draws its next move by the weights after each attack, the same ones for the same seed (D175)")
    {
        const auto slotsUsed = [](std::uint32_t seed)
        {
            Fixture f(seed);
            f.tuning.rest = {0.05f, 0.05f};
            const EntityID wild = f.opponent({440.f, 400.f}, {*AIMoves::of(dash(), 0, kTile),
                                                              *AIMoves::of(projectile(), 1, kTile),
                                                              *AIMoves::of(cone(), 3, kTile)});
            f.ai(wild).moves[0].weight = 50;
            f.ai(wild).moves[1].weight = 30;
            f.ai(wild).moves[2].weight = 20;
            std::vector<std::size_t> slots;
            for (int i = 0; i < 60 * 40; ++i)
            {
                const auto attack = f.think(wild);
                if (!attack)
                    continue;
                slots.push_back(attack->slot.value());
                REQUIRE(ActorAction::start(f.action(wild), UsingMove{{}, "attack", DashState{}}));
                (void)f.think(wild); // it uses the move, which is over at once
                ActorAction::finish(f.action(wild));
            }
            return slots;
        };
        const std::vector<std::size_t> slots = slotsUsed(5);
        REQUIRE(slots.size() > 250);
        const auto share = [&slots](std::size_t slot)
        { return static_cast<float>(std::ranges::count(slots, slot)) / static_cast<float>(slots.size()); };
        CHECK(std::abs(share(0) - 0.5f) < 0.1f);
        CHECK(std::abs(share(1) - 0.3f) < 0.1f);
        CHECK(std::abs(share(3) - 0.2f) < 0.1f);
        CHECK(slotsUsed(5) == slots);
        CHECK(slotsUsed(6) != slots);
    }

    TEST_CASE("it draws only among the moves off cooldown, and rests on while there is none (D174)")
    {
        Fixture f;
        const EntityID wild = f.opponent({440.f, 400.f}, {*AIMoves::of(dash(), 0, kTile),
                                                          *AIMoves::of(projectile(), 1, kTile),
                                                          *AIMoves::of(cone(), 3, kTile)});
        auto &cooldowns = f.registry.get<CombatantComponent>(wild)->cooldowns;
        cooldowns = {5.f, 0.f, 0.f, 5.f};
        for (int i = 0; i < 30; ++i)
        {
            f.ai(wild).state = AIWaiting{};
            const auto attack = f.think(wild);
            REQUIRE(attack.has_value());
            CHECK(attack->slot == std::size_t{1});
        }

        cooldowns = {5.f, 5.f, 0.f, 5.f}; // slot 2 is empty
        f.ai(wild).state = AIResting{0.1f, 0.f};
        for (int i = 0; i < 60; ++i)
            REQUIRE_FALSE(f.think(wild).has_value());
        CHECK(std::holds_alternative<AIResting>(f.ai(wild).state));
        cooldowns[3] = 0.f;
        const auto attack = f.think(wild);
        REQUIRE(attack.has_value());
        CHECK(attack->slot == std::size_t{3});
    }

    TEST_CASE("it goes for the move it has chosen, though another would reach - after a while out of reach it draws another one")
    {
        for (std::uint32_t seed = 1; seed <= 10; ++seed) // it never draws the one it gave up
        {
            Fixture f(seed);
            const EntityID wild =
                f.opponent({530.f, 400.f}, {*AIMoves::of(dash(), 0, kTile), *AIMoves::of(projectile(), 1, kTile)});
            f.ai(wild).state = AIApproaching{0}; // the projectile would reach
            int steps = 0;
            std::optional<AttackRequest> attack;
            while (!attack && steps < 60 * 7) // it isn't moved: the player keeps its distance
            {
                attack = f.think(wild);
                ++steps;
                if (static_cast<float>(steps) * Fixture::kDt < BattleAISystem::CHOICE_LIMIT - 0.1f)
                {
                    REQUIRE_FALSE(attack.has_value());
                    REQUIRE(std::get<AIApproaching>(f.ai(wild).state).move == 0);
                    REQUIRE(f.intent(wild).move.x < 0.f);
                }
            }
            REQUIRE(attack.has_value());
            CHECK(attack->slot == 1);
        }
    }

    TEST_CASE("with a wall or a high prop in the way it walks on and keeps its choice - a wave and a dash don't ask")
    {
        for (const bool ranged : {true, false})
        {
            CAPTURE(ranged);
            const std::vector<std::shared_ptr<MoveMotion>> motions =
                ranged ? std::vector<std::shared_ptr<MoveMotion>>{std::make_shared<ProjectileMotion>(projectile()),
                                                                  std::make_shared<BurstMotion>(burstAt()),
                                                                  std::make_shared<ConeMotion>(cone())}
                       : std::vector<std::shared_ptr<MoveMotion>>{std::make_shared<WaveMotion>(wave()),
                                                                  std::make_shared<DashMotion>(dash())};
            for (const auto &motion : motions)
            {
                Fixture f;
                const EntityID prop = f.box({430.f, 400.f}, 10.f, 60.f, kUnbounded);
                const EntityID wild = f.opponent({460.f, 400.f}, *motion);
                CHECK(f.think(wild).has_value() == !ranged);
                if (!ranged)
                    continue;
                CHECK(f.intent(wild).move.x < 0.f);
                for (int i = 0; i < 60 * 8; ++i)
                    REQUIRE_FALSE(f.think(wild).has_value());
                REQUIRE(std::holds_alternative<AIApproaching>(f.ai(wild).state));
                CHECK(std::get<AIApproaching>(f.ai(wild).state).outOfReach == 0.f); // it is in reach: the way is what isn't free

                f.registry.get<engine::CollisionComponent>(prop)->sizeZ = 6.f; // lower than the move
                CHECK(f.think(wild).has_value());
            }
        }
    }

    TEST_CASE("it stands while it blows its cone, though its rules let it walk")
    {
        Fixture f;
        const EntityID wild = f.opponent({560.f, 400.f}, cone());
        REQUIRE_FALSE(f.think(wild).has_value());
        REQUIRE(f.intent(wild).move.x < 0.f);
        ConeState blowing;
        blowing.blowing = true;
        REQUIRE(ActorAction::start(f.action(wild), UsingMove{{}, "attack", blowing}));
        f.think(wild);
        CHECK(f.intent(wild).move == Vec2f{0.f, 0.f});
    }

    TEST_CASE("a walking player steps out of the way of an aim at them - one aimed ahead hits, unless they turn (D170)")
    {
        const std::vector<std::shared_ptr<MoveMotion>> motions{std::make_shared<ProjectileMotion>(projectile()),
                                                               std::make_shared<BurstMotion>(burstAt())};
        for (const auto &motion : motions)
        {
            for (const bool ahead : {false, true})
            {
                CAPTURE(ahead);
                Fixture f;
                f.registry.get<VelocityComponent>(f.user)->vy = 128.f; // 2 tiles/s, as the player's
                const EntityID wild = f.opponent({470.f, 400.f}, *motion);
                f.ai(wild).aimsAhead = ahead;
                const auto attack = f.think(wild);
                REQUIRE(attack.has_value());
                CHECK((attack->aim.y > 440.f) == ahead);
                CHECK(f.playOut(wild, *motion, attack->aim) == ahead);

                Fixture turning;
                const EntityID other = turning.opponent({470.f, 400.f}, *motion);
                turning.registry.get<VelocityComponent>(turning.user)->vy = -128.f; // after the aim was taken
                CHECK_FALSE(turning.playOut(other, *motion, attack->aim));
            }
        }
    }

    TEST_CASE("it aims at a player who is hurt, walks past it or behind a wall as if they stood, and never leads a cone")
    {
        const auto aimAt = [](Fixture &f, const MoveMotion &motion, Vec2f velocity)
        {
            auto *v = f.registry.get<VelocityComponent>(f.user);
            v->vx = velocity.x;
            v->vy = velocity.y;
            const EntityID wild = f.opponent({470.f, 400.f}, motion);
            f.ai(wild).aimsAhead = true;
            const auto attack = f.think(wild);
            REQUIRE(attack.has_value());
            return attack->aim;
        };
        const Vec2f middle{400.f, 400.f};

        Fixture hurt;
        (void)ActorAction::hurt(hurt.action(hurt.user), 0.2f);
        CHECK(aimAt(hurt, projectile(), {0.f, 128.f}) == middle);

        Fixture past;
        CHECK(aimAt(past, projectile(), {192.f, 0.f}) == middle); // sprinting: it would be behind the opponent

        Fixture walled;
        walled.box({430.f, 460.f}, 60.f, 10.f, kUnbounded); // between the opponent and where they go
        CHECK(aimAt(walled, projectile(), {0.f, 128.f}) == middle);

        Fixture jet;
        CHECK(aimAt(jet, cone(), {0.f, 128.f}) == middle);
    }
}

} // namespace pokemon_rpg
