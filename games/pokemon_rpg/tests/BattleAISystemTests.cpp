// Tests for BattleAISystem (pokemon_rpg/ecs/battle/BattleAISystem.h), on a bare
// registry: approaching, attacking in reach only, the cooldown and its
// jitter, the same choices for the same seed, and doing nothing outside a
// battle or mid-dash. BattleDirector's part (using the intent, the cooldown)
// is emulated by fightFor; the session tests run the real one. The AI writes
// intents only (docs/11_actor_state, M03a): its walk is the intent's `move`, a
// unit vector that AIMovement turns into velocity and gait.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAISystem.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Vec2f;

namespace
{
    constexpr float kStep = 1.f / 60.f;
    constexpr float kReach = 64.f;    // a dash of 1 tile at 64 px
    constexpr float kSpeed = 60.f;    // px/s, what AIMovement would move it at
    const Vec2f kEarlier{0.6f, 0.8f}; // an intent left from before the step
    constexpr float kCooldown = 0.8f; // Tackle's

    // 16 x 16 boxes at offset 0: the box of (x, y) is (x - 8, y - 16), its centre (x, y - 8).
    struct Fixture
    {
        explicit Fixture(std::uint32_t seed = 1) : random(seed) {}

        Registry registry;
        Random random;
        EntityID player = combatant(0.f, 0.f, BattleSide::Player);

        EntityID combatant(float x, float y, BattleSide side)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
            registry.add<CombatantComponent>(id).side = side;
            return id;
        }

        // An opponent whose box's left edge is `gap` px right of the player's box.
        EntityID opponent(float gap, float y = 0.f, float reach = kReach)
        {
            const EntityID id = combatant(16.f + gap, y, BattleSide::Opponent);
            registry.add<ActorIntentComponent>(id).move = kEarlier;
            BattleAIComponent ai;
            ai.preferredRange = reach;
            registry.add<BattleAIComponent>(id, ai);
            return id;
        }

        void update() { BattleAISystem::update(registry, player, random, kStep); }

        CombatantComponent &side(EntityID id) { return *registry.get<CombatantComponent>(id); }
        Vec2f move(EntityID id) { return registry.get<ActorIntentComponent>(id)->move; }
        // Looked up each time: adding another opponent's intent may move this one.
        std::optional<AttackRequest> &attack(EntityID id) { return registry.get<ActorIntentComponent>(id)->attack; }

        // `steps` fixed steps of the AI, then of BattleDirector::update's part
        // for `id`: the cooldown counts down, and an attack intent is cleared
        // and starts the cooldown. The times of the attacks, in seconds.
        std::vector<float> fightFor(EntityID id, int steps)
        {
            std::vector<float> attacks;
            for (int i = 0; i < steps; ++i)
            {
                update();
                CombatantComponent &c = side(id);
                c.cooldown = std::max(0.f, c.cooldown - kStep);
                if (attack(id))
                {
                    attack(id).reset();
                    c.cooldown = kCooldown;
                    attacks.push_back(static_cast<float>(i) * kStep);
                }
            }
            return attacks;
        }
    };
}

TEST_SUITE("BattleAISystem")
{
    TEST_CASE("out of reach the opponent asks to walk towards the player's box centre, and doesn't attack")
    {
        Fixture f;
        const EntityID wild = f.opponent(100.f, 30.f); // box centre (116, 22); the player's (0, -8)
        f.update();

        const float dx = 0.f - 116.f;
        const float dy = -8.f - 22.f;
        const float length = std::sqrt(dx * dx + dy * dy);
        CHECK(f.move(wild).x == doctest::Approx(dx / length));
        CHECK(f.move(wild).y == doctest::Approx(dy / length));
        CHECK_FALSE(f.attack(wild).has_value());
    }

    TEST_CASE("in reach the opponent stops and attacks with slot 0, aimed at the player's box centre")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f);
        f.update();

        CHECK(f.move(wild) == Vec2f{0.f, 0.f});
        REQUIRE(f.attack(wild).has_value());
        const AttackRequest attack = *f.attack(wild);
        CHECK(attack.slot == 0);
        CHECK(attack.aim.x == doctest::Approx(0.f));
        CHECK(attack.aim.y == doctest::Approx(-8.f));
    }

    TEST_CASE("the reach is the gap between the boxes along the aim, with a margin of REACH_FRACTION")
    {
        const float edge = kReach * BattleAISystem::REACH_FRACTION; // 57.6 px
        Fixture f;
        const EntityID inside = f.opponent(edge - 0.5f);
        const EntityID below = f.opponent(edge + 0.5f, 100.f); // 100 px lower: farther along its own aim
        f.update();
        CHECK(f.attack(inside).has_value());
        CHECK_FALSE(f.attack(below).has_value());
        CHECK(f.move(below) != Vec2f{0.f, 0.f}); // walks

        Fixture g;
        const EntityID justOut = g.opponent(edge + 0.5f);
        g.update();
        CHECK_FALSE(g.attack(justOut).has_value());
        CHECK(g.move(justOut).x < 0.f); // closes in, to the left
    }

    TEST_CASE("a walking opponent attacks once it has closed in, and not before")
    {
        Fixture f;
        const EntityID wild = f.opponent(120.f);
        int steps = 0;
        while (!f.attack(wild).has_value() && steps < 240)
        {
            f.update();
            auto *pos = f.registry.get<PositionComponent>(wild); // AIMovement's job, by hand: nothing blocks
            pos->x += f.move(wild).x * kSpeed * kStep;
            pos->y += f.move(wild).y * kSpeed * kStep;
            ++steps;
        }
        REQUIRE(f.attack(wild).has_value());
        const float gap = f.registry.get<PositionComponent>(wild)->x - 16.f;
        CHECK(gap <= kReach * BattleAISystem::REACH_FRACTION);
        CHECK(gap > kReach * BattleAISystem::REACH_FRACTION - kSpeed * kStep - 0.01f); // stopped as soon as in reach
    }

    TEST_CASE("the opponent waits out its cooldown, then 0 to 0.5 s of jitter, before each attack")
    {
        Fixture f(7);
        const EntityID wild = f.opponent(40.f);
        f.side(wild).cooldown = 0.5f;
        f.update();
        CHECK_FALSE(f.attack(wild).has_value()); // on cooldown

        f.side(wild).cooldown = 0.f;
        const std::vector<float> attacks = f.fightFor(wild, 60 * 12);
        REQUIRE(attacks.size() >= 8);
        CHECK(attacks[0] == 0.f); // the first one at once: no jitter is drawn before it
        bool varies = false;
        for (std::size_t i = 1; i < attacks.size(); ++i)
        {
            const float gap = attacks[i] - attacks[i - 1];
            CHECK(gap >= kCooldown - 1e-4f);
            CHECK(gap <= kCooldown + 0.5f + 3 * kStep);
            varies = varies || std::abs(gap - (attacks[1] - attacks[0])) > kStep / 2.f;
        }
        CHECK(varies); // the jitter isn't the same every time
    }

    TEST_CASE("the jitter doesn't count down during the cooldown")
    {
        Fixture f(3);
        const EntityID wild = f.opponent(40.f);
        f.update();
        REQUIRE(f.attack(wild).has_value());
        const float jitter = f.registry.get<BattleAIComponent>(wild)->thinkTimer;
        CHECK(jitter >= 0.f);
        CHECK(jitter <= 0.5f);

        f.attack(wild).reset();
        f.side(wild).cooldown = kCooldown;
        for (int i = 0; i < 30; ++i) // half the cooldown
            f.update();
        CHECK(f.registry.get<BattleAIComponent>(wild)->thinkTimer == jitter);
        CHECK_FALSE(f.attack(wild).has_value());
    }

    TEST_CASE("an attack the director refused is set again after the next jitter")
    {
        Fixture f(5);
        const EntityID wild = f.opponent(40.f);
        f.update();
        REQUIRE(f.attack(wild).has_value());
        f.attack(wild).reset(); // refused: no cooldown started

        int steps = 0;
        while (!f.attack(wild).has_value() && steps < 60)
        {
            f.update();
            ++steps;
        }
        CHECK(f.attack(wild).has_value());
        CHECK(steps <= 31); // 0.5 s at most, and a step for the rounding
    }

    TEST_CASE("the same seed gives the same attacks, step for step")
    {
        auto run = [](std::uint32_t seed)
        {
            Fixture f(seed);
            const EntityID wild = f.opponent(40.f);
            return f.fightFor(wild, 60 * 10);
        };
        const std::vector<float> first = run(11);
        CHECK(first.size() >= 6);
        CHECK(run(11) == first);
    }

    TEST_CASE("mid-dash the opponent is left alone")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f);
        f.registry.add<ActionComponent>(wild, ActionComponent{UsingMove{{}, "walk", DashState{}}, std::nullopt});
        f.update();
        CHECK(f.move(wild) == kEarlier); // untouched
        CHECK_FALSE(f.attack(wild).has_value());
    }

    TEST_CASE("a hurt opponent is left alone: it neither walks nor presses, and attacks once it has recovered (D105)")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f); // in reach
        f.registry.add<ActionComponent>(wild, ActionComponent{Hurt{0.2f}, std::nullopt});
        f.update();
        CHECK(f.move(wild) == kEarlier); // untouched: MovementSystem ignores it while hurt
        CHECK_FALSE(f.attack(wild).has_value());

        f.registry.get<ActionComponent>(wild)->state = Ready{};
        f.update();
        CHECK(f.attack(wild).has_value());
    }

    TEST_CASE("an opponent with no reach stands still and never attacks")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f, 0.f, 0.f);
        CHECK(f.fightFor(wild, 120).empty());
        CHECK(f.move(wild) == Vec2f{0.f, 0.f});
    }

    TEST_CASE("when the battle is over the AI does nothing: the player isn't a combatant, or the opponent isn't")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f);
        f.registry.remove<CombatantComponent>(f.player);
        f.update();
        CHECK_FALSE(f.attack(wild).has_value());
        CHECK(f.move(wild) == kEarlier);

        Fixture g;
        const EntityID other = g.opponent(100.f);
        g.registry.remove<CombatantComponent>(other); // its AI component left on: the system asks for both
        g.update();
        CHECK(g.move(other) == kEarlier);
    }
}

} // namespace pokemon_rpg
