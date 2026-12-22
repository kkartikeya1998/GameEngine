// Tests for BattleAISystem (pokemon_rpg/ecs/battle/BattleAISystem.h), on a bare
// registry: approaching, attacking in reach only, the rest after a move (D172, D173),
// the same choices for the same seed, and doing nothing outside a
// battle or mid-dash. BattleDirector's part (using the intent, the cooldown)
// is emulated by fightFor; the session tests run the real one. The AI writes
// intents only (docs/11_actor_state, M03a): its walk is the intent's `move`, a
// unit vector that AIMovement turns into velocity and gait. Several opponents
// (group_battle G03): the turns, circling and the reserves; Group
// emulates the rest of the step for them. Everyone here knows one move, a dash; the choice
// among several and the other motions are in AIMovesTests.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/math/AABB.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/BattleAISystem.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/session/SessionNavigation.h"
#include "pokemon_rpg/world/Map.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::VelocityComponent;

namespace
{
    constexpr float kStep = 1.f / 60.f;
    constexpr float kReach = 64.f;    // a dash of 1 tile at 64 px
    constexpr float kSpeed = 60.f;    // px/s, what AIMovement would move it at
    const Vec2f kEarlier{0.6f, 0.8f}; // an intent left from before the step
    constexpr float kCooldown = 0.8f; // Tackle's
    constexpr float kCircle = 90.f;   // px between the middles of two 16 x 16 boxes, one of which circles
    constexpr int kMoveSteps = 12;    // how long a move takes here

    // How far a square box reaches from its middle: half its diagonal.
    float radiusOf(float side) { return std::hypot(side, side) / 2.f; }

    // 16 x 16 boxes at offset 0: the box of (x, y) is (x - 8, y - 16), its centre (x, y - 8).
    struct Fixture
    {
        explicit Fixture(std::uint32_t seed = 1) : random(seed) {}

        Registry registry;
        Map map{4, 4, 64}; // a dash doesn't ask what is in its way
        SpatialIndex spatial;
        SessionNavigation navigation{map, registry, spatial};
        Random random;
        // One attacks, the others circle at 90 px, the reserves at 130. Every rest is 1 s.
        BattleAISystem::Tuning tuning{1, kCircle - 2.f * radiusOf(16.f), 130.f, {1.f, 1.f}};
        int opponents = 0; // made so far: the next one's place in the roster
        EntityID player = combatant(0.f, 0.f, BattleSide::Player);

        EntityID combatant(float x, float y, BattleSide side)
        {
            const EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 16.f, 16.f);
            registry.add<CombatantComponent>(id).side = side;
            return id;
        }

        // An opponent whose box's left edge is `gap` px right of the player's box. With no
        // reach it knows no move.
        EntityID opponent(float gap, float y = 0.f, float reach = kReach)
        {
            const EntityID id = combatant(16.f + gap, y, BattleSide::Opponent);
            registry.add<ActorIntentComponent>(id).move = kEarlier;
            BattleAIComponent ai;
            if (reach > 0.f)
                ai.moves = {AIMove{.kind = AIMove::Kind::Dash, .slot = 0, .range = reach}};
            ai.order = opponents++;
            registry.add<BattleAIComponent>(id, ai);
            return id;
        }

        // Gives it a square box of `side` px, with its middle where it was.
        void resize(EntityID id, float side)
        {
            auto *box = registry.get<CollisionComponent>(id);
            box->offsetY += (side - box->height) / 2.f;
            box->width = side;
            box->height = side;
        }

        // The same, waiting in reserve (D137).
        EntityID reserve(float gap)
        {
            const EntityID id = opponent(gap);
            registry.remove<CombatantComponent>(id);
            registry.add<ReserveComponent>(id);
            return id;
        }

        void update() { BattleAISystem::update(registry, navigation, spatial, player, tuning, random, kStep); }

        BattleAIComponent &ai(EntityID id) { return *registry.get<BattleAIComponent>(id); }
        template <typename State>
        bool is(EntityID id) { return std::holds_alternative<State>(ai(id).state); }
        ActionComponent &action(EntityID id)
        {
            return registry.has<ActionComponent>(id) ? *registry.get<ActionComponent>(id)
                                                     : registry.add<ActionComponent>(id);
        }

        // AIMovement's job for one step, by hand: nothing blocks.
        void walk(EntityID id)
        {
            auto *pos = registry.get<PositionComponent>(id);
            pos->x += move(id).x * kSpeed * kStep;
            pos->y += move(id).y * kSpeed * kStep;
        }

        // From box centre to box centre; the player stands at (0, 0).
        float distance(EntityID id) const
        {
            const auto *pos = registry.get<PositionComponent>(id);
            return std::hypot(pos->x, pos->y);
        }

        CombatantComponent &side(EntityID id) { return *registry.get<CombatantComponent>(id); }
        Vec2f move(EntityID id) { return registry.get<ActorIntentComponent>(id)->move; }
        // Looked up each time: adding another opponent's intent may move this one.
        std::optional<AttackRequest> &attack(EntityID id) { return registry.get<ActorIntentComponent>(id)->attack; }

        // `steps` fixed steps of the AI, then of BattleDirector::update's part for `id`: the
        // cooldown counts down, and an attack intent is cleared, starts the cooldown and a
        // move of kMoveSteps. The times of the attacks, in seconds.
        std::vector<float> fightFor(EntityID id, int steps, float cooldown = kCooldown)
        {
            std::vector<float> attacks;
            int moveLeft = 0;
            for (int i = 0; i < steps; ++i)
            {
                update();
                CombatantComponent &c = side(id);
                c.cooldowns[0] = std::max(0.f, c.cooldowns[0] - kStep);
                if (moveLeft > 0 && --moveLeft == 0)
                    action(id).state = Ready{};
                if (!attack(id))
                    continue;
                attack(id).reset();
                action(id).state = UsingMove{{}, "walk", DashState{}};
                moveLeft = kMoveSteps;
                c.cooldowns[0] = cooldown;
                attacks.push_back(static_cast<float>(i) * kStep);
            }
            return attacks;
        }
    };

    float length(Vec2f v) { return std::hypot(v.x, v.y); }

    // `count` opponents in reach, in the roster's order, with BattleDirector's and
    // AIMovement's part done for them: they walk, their cooldowns run down, an
    // attack starts a move of kMoveSteps in which they stand.
    struct Group : Fixture
    {
        std::vector<EntityID> birds;
        std::vector<int> movesLeft;
        std::vector<std::size_t> attacks; // who began a move, in order

        explicit Group(int count) : movesLeft(static_cast<std::size_t>(count), 0)
        {
            for (int i = 0; i < count; ++i)
            {
                birds.push_back(opponent(40.f, static_cast<float>(i - count / 2) * 24.f));
                registry.add<ActionComponent>(birds.back());
            }
        }

        ActionComponent &action(std::size_t bird) { return Fixture::action(birds[bird]); }

        void step()
        {
            update();
            for (std::size_t i = 0; i < birds.size(); ++i)
            {
                const EntityID id = birds[i];
                side(id).cooldowns[0] = std::max(0.f, side(id).cooldowns[0] - kStep);
                if (movesLeft[i] > 0)
                {
                    if (--movesLeft[i] == 0)
                        action(i).state = Ready{};
                    continue;
                }
                walk(id);
                if (!attack(id))
                    continue;
                attack(id).reset();
                action(i).state = UsingMove{{}, "walk", DashState{}};
                movesLeft[i] = kMoveSteps;
                side(id).cooldowns[0] = kCooldown;
                attacks.push_back(i);
            }
        }

        int usingMoves() const
        {
            return static_cast<int>(std::ranges::count_if(movesLeft, [](int left) { return left > 0; }));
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

    TEST_CASE("in reach the opponent stops and attacks with its move, aimed at the player's box centre")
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
        f.tuning.attackers = 2; // both on their turn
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

    TEST_CASE("after each move the opponent rests a random time from the tuning's range, then attacks again")
    {
        Fixture f(7);
        f.tuning.rest = {1.f, 1.5f};
        const EntityID wild = f.opponent(40.f);
        const std::vector<float> attacks = f.fightFor(wild, 60 * 30);
        REQUIRE(attacks.size() >= 15);
        CHECK(attacks[0] == 0.f); // the first one at once: no rest before it
        const float move = static_cast<float>(kMoveSteps) * kStep;
        float shortest = 10.f;
        float longest = 0.f;
        for (std::size_t i = 1; i < attacks.size(); ++i)
        {
            const float rest = attacks[i] - attacks[i - 1] - move;
            CHECK(rest >= 1.f - 1e-3f);
            CHECK(rest <= 1.5f + 3 * kStep);
            shortest = std::min(shortest, rest);
            longest = std::max(longest, rest);
        }
        CHECK(longest - shortest > 0.2f);
    }

    TEST_CASE("it rests on until its only move is off cooldown")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f);
        const std::vector<float> attacks = f.fightFor(wild, 60 * 10, 2.5f);
        REQUIRE(attacks.size() >= 3);
        for (std::size_t i = 1; i < attacks.size(); ++i)
        {
            CHECK(attacks[i] - attacks[i - 1] >= 2.5f - 1e-3f);
            CHECK(attacks[i] - attacks[i - 1] <= 2.5f + 3 * kStep);
        }
    }

    TEST_CASE("a rest is spent standing or walking round the player, either way, at the distance it is at")
    {
        int stands = 0;
        int clockwise = 0;
        int other = 0;
        for (std::uint32_t seed = 1; seed <= 60; ++seed)
        {
            CAPTURE(seed);
            Fixture f(seed);
            const EntityID wild = f.opponent(40.f);
            f.ai(wild).state = AIAttacking{}; // its move has just ended
            const float before = std::hypot(56.f, 0.f);
            f.update();
            REQUIRE(f.is<AIResting>(wild));
            const Vec2f first = f.move(wild); // the player is to the left of it, so clockwise is down
            if (first == Vec2f{0.f, 0.f})
                ++stands;
            else
                ++(first.y > 0.f ? clockwise : other);
            for (int i = 0; i < 55; ++i)
            {
                REQUIRE(f.is<AIResting>(wild));
                REQUIRE_FALSE(f.attack(wild).has_value());
                CHECK((length(f.move(wild)) < 0.5f) == (stands > 0 && first == Vec2f{0.f, 0.f}));
                f.walk(wild);
                f.update();
            }
            CHECK(std::abs(f.distance(wild) - before) < 1.f);
        }
        CHECK(stands >= 15);
        CHECK(clockwise >= 5);
        CHECK(other >= 5);
    }

    TEST_CASE("a hit while it rests doesn't make the rest longer")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f);
        f.ai(wild).state = AIResting{1.f, 0.f};
        f.action(wild).state = Hurt{0.2f};
        for (int i = 0; i < 30; ++i)
            f.update();
        f.action(wild).state = Ready{};
        for (int i = 0; i < 29; ++i)
            f.update();
        CHECK(f.is<AIResting>(wild));
        for (int i = 0; i < 2; ++i)
            f.update();
        CHECK(f.attack(wild).has_value());
    }

    TEST_CASE("an attack the director refused is set again in the next step")
    {
        Fixture f(5);
        const EntityID wild = f.opponent(40.f);
        for (int i = 0; i < 3; ++i)
        {
            f.update();
            REQUIRE(f.attack(wild).has_value());
            f.attack(wild).reset(); // refused: no move has begun
        }
    }

    TEST_CASE("the same seed gives the same attacks, step for step")
    {
        auto run = [](std::uint32_t seed)
        {
            Fixture f(seed);
            f.tuning.rest = {1.f, 1.5f};
            const EntityID wild = f.opponent(40.f);
            return f.fightFor(wild, 60 * 10);
        };
        const std::vector<float> first = run(11);
        CHECK(first.size() >= 6);
        CHECK(run(11) == first);
        CHECK(run(12) != first);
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

    TEST_CASE("an opponent without a move stands still and never attacks")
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
        g.registry.remove<CombatantComponent>(other); // its AI component left on: neither fighting nor in reserve
        g.update();
        CHECK(g.move(other) == kEarlier);
    }

    // --- turns (group_battle G03, D129, D137) ---

    TEST_CASE("a single opponent never waits for a turn, and goes from each state to the next")
    {
        Fixture f;
        const EntityID wild = f.opponent(40.f);
        std::vector<std::size_t> states; // AIState's indices, each change
        for (int i = 0; i < 60 * 6; ++i)
        {
            (void)f.fightFor(wild, 1);
            if (f.attack(wild))
                f.attack(wild).reset();
            if (states.empty() || states.back() != f.ai(wild).state.index())
                states.push_back(f.ai(wild).state.index());
            if (f.is<AIAttacking>(wild))
                f.action(wild).state = Ready{}; // fightFor ends a move only within one call
        }
        REQUIRE(states.size() >= 9);
        for (std::size_t i = 0; i < states.size(); ++i)
        {
            CAPTURE(i);
            CHECK(states[i] == i % 3 + 1); // approaching, attacking, resting
        }
    }

    TEST_CASE("three opponents attack one at a time, over and over in the order they waited")
    {
        Group g(3);
        for (int i = 0; i < 60 * 12; ++i)
        {
            g.step();
            REQUIRE(g.usingMoves() <= 1);
        }
        REQUIRE(g.attacks.size() >= 15);
        for (std::size_t i = 0; i < g.attacks.size(); ++i)
        {
            CAPTURE(i);
            CHECK(g.attacks[i] == i % 3);
        }
    }

    TEST_CASE("the turn goes to the one that has waited longest, a tie to the first in the roster")
    {
        Fixture f;
        const EntityID a = f.opponent(40.f, -24.f);
        const EntityID b = f.opponent(40.f, 0.f);
        const EntityID c = f.opponent(40.f, 24.f);
        f.ai(a).order = 2; // the roster's order, not the registry's
        f.ai(b).order = 1;
        f.ai(c).order = 0;
        f.update();
        CHECK(f.is<AIApproaching>(c));
        CHECK(f.is<AIWaiting>(a));
        CHECK(f.is<AIWaiting>(b));
        CHECK(f.attack(c).has_value());
        CHECK_FALSE(f.attack(a).has_value());
        CHECK_FALSE(f.attack(b).has_value());

        f.registry.destroy(c); // beaten: the turn is free at once
        f.ai(a).state = AIWaiting{2.f};
        f.ai(b).state = AIWaiting{1.f};
        f.update();
        CHECK(f.is<AIApproaching>(a));
        CHECK(f.is<AIWaiting>(b));
    }

    TEST_CASE("a hit that cuts its move short ends the turn and starts its rest - one before its move doesn't")
    {
        Group g(2);
        g.step();
        REQUIRE(g.usingMoves() == 1);
        g.step(); // it is seen using the move
        REQUIRE(g.is<AIAttacking>(g.birds[0]));
        g.action(0).state = Hurt{0.2f};
        g.update();
        CHECK(g.is<AIResting>(g.birds[0]));
        CHECK(g.is<AIApproaching>(g.birds[1]));

        Group h(2);
        h.update(); // on its turn, but its move hasn't begun
        REQUIRE(h.is<AIApproaching>(h.birds[0]));
        h.action(0).state = Hurt{0.2f};
        h.update();
        h.action(0).state = Ready{};
        h.update();
        CHECK(h.is<AIApproaching>(h.birds[0]));
    }

    TEST_CASE("a turn without a move passes on after 3 s, without a rest")
    {
        Fixture f;
        const EntityID a = f.opponent(300.f);
        const EntityID b = f.opponent(300.f, 60.f);
        f.update();
        REQUIRE(f.is<AIApproaching>(a));
        int steps = 0;
        while (!f.is<AIApproaching>(b) && steps < 300) // nobody moves them: stuck
        {
            f.update();
            ++steps;
        }
        CHECK(steps >= 179);
        CHECK(steps <= 182);
        CHECK(f.is<AIWaiting>(a));
        CHECK(f.move(a) != Vec2f{0.f, 0.f});
    }

    TEST_CASE("in a group an opponent rests after its attack, then circles until its turn comes")
    {
        Fixture f;
        const EntityID a = f.opponent(40.f);
        const EntityID b = f.opponent(300.f);
        f.ai(a).state = AIResting{1.f, 0.f};
        f.ai(b).state = AIApproaching{};
        for (int i = 0; i < 59; ++i) // 1 s is 60 steps
        {
            f.update();
            REQUIRE(f.is<AIResting>(a));
            REQUIRE(f.move(a) == Vec2f{0.f, 0.f});
            REQUIRE_FALSE(f.attack(a).has_value());
        }
        for (int i = 0; i < 3; ++i)
            f.update();
        CHECK(f.is<AIWaiting>(a));
        CHECK(f.move(a) != Vec2f{0.f, 0.f});
        CHECK_FALSE(f.attack(a).has_value()); // in reach, but not its turn
    }

    TEST_CASE("with two attackers two of three have the turn")
    {
        Group g(3);
        g.tuning.attackers = 2;
        int most = 0;
        for (int i = 0; i < 60 * 12; ++i)
        {
            g.step();
            most = std::max(most, g.usingMoves());
        }
        CHECK(most == 2);
        for (std::size_t bird = 0; bird < 3; ++bird)
        {
            CHECK(std::ranges::count(g.attacks, bird) >= 4);
        }
    }

    TEST_CASE("the last one left finishes its rest, then has the turn in the same step")
    {
        Fixture f;
        const EntityID a = f.opponent(40.f);
        const EntityID b = f.opponent(40.f, 20.f);
        f.ai(a).state = AIApproaching{};
        f.ai(b).state = AIResting{0.5f, 0.f};
        f.update();
        f.registry.destroy(a);
        for (int i = 0; i < 28; ++i)
        {
            f.update();
            REQUIRE(f.is<AIResting>(b));
        }
        for (int i = 0; i < 2; ++i)
            f.update();
        CHECK(f.is<AIApproaching>(b));
        CHECK(f.attack(b).has_value());
    }

    TEST_CASE("an opponent without a move takes no turn and doesn't make another wait")
    {
        Fixture f;
        const EntityID idle = f.opponent(40.f, 0.f, 0.f);
        const EntityID wild = f.opponent(40.f, 20.f);
        f.update();
        CHECK(f.move(idle) == Vec2f{0.f, 0.f});
        CHECK(f.is<AIWaiting>(idle));
        CHECK(f.attack(wild).has_value());
    }

    TEST_CASE("a waiting opponent keeps the circle's distance and goes round the player")
    {
        Fixture f;
        const EntityID a = f.opponent(300.f, 200.f); // has the turn, and isn't moved: for 3 s
        const EntityID b = f.opponent(79.f);         // 95 px away, the circle is 90
        for (int i = 0; i < 120; ++i)
        {
            f.update();
            REQUIRE(f.is<AIWaiting>(b));
            CHECK(length(f.move(b)) == doctest::Approx(1.f));
            f.walk(b);
        }
        CHECK(f.is<AIApproaching>(a));
        CHECK(std::abs(f.distance(b) - kCircle) < 1.f);
        CHECK(f.registry.get<PositionComponent>(b)->y > 40.f); // clockwise: down from the right
    }

    // D209: the circle is measured between the bodies.
    TEST_CASE("a large opponent circles farther out than a small one, by the difference of their radii, and none beyond the reserves")
    {
        // The distance of the middles at which an opponent with a box of `side` px circles a player with one of `playerSide`.
        const auto circledAt = [](float side, float playerSide)
        {
            Fixture f;
            f.resize(f.player, playerSide);
            const EntityID turn = f.opponent(300.f, 200.f); // has the turn, and isn't moved
            const EntityID waiting = f.opponent(84.f);
            f.resize(waiting, side);
            for (int i = 0; i < 60 * 10; ++i)
            {
                f.ai(turn).state = AIApproaching{}; // it doesn't lose it either
                f.update();
                REQUIRE(f.is<AIWaiting>(waiting));
                f.walk(waiting);
            }
            return f.distance(waiting);
        };

        const float small = circledAt(16.f, 16.f);
        CHECK(std::abs(small - kCircle) < 1.f);
        CHECK(std::abs(circledAt(40.f, 16.f) - small - (radiusOf(40.f) - radiusOf(16.f))) < 1.f);
        CHECK(std::abs(circledAt(16.f, 40.f) - small - (radiusOf(40.f) - radiusOf(16.f))) < 1.f); // the player's counts as much

        const float reserves = Fixture{}.tuning.reserveCircle;
        REQUIRE(Fixture{}.tuning.circle + 2.f * radiusOf(64.f) > reserves);
        CHECK(std::abs(circledAt(64.f, 64.f) - reserves) < 1.f);
    }

    TEST_CASE("a reserve reaches its circle from inside, on it and outside, stays on it and never attacks")
    {
        for (const float start : {30.f, 130.f, 400.f})
        {
            CAPTURE(start);
            Fixture f;
            const EntityID wild = f.reserve(start - 16.f);
            const EntityID fighter = f.opponent(40.f, 30.f);
            f.update();
            CHECK(f.attack(fighter).has_value()); // a reserve doesn't count: it has the turn
            for (int i = 0; i < 60 * 15; ++i)
            {
                f.update();
                f.walk(wild);
                REQUIRE_FALSE(f.attack(wild).has_value());
            }
            CHECK(std::abs(f.distance(wild) - f.tuning.reserveCircle) < 1.f);

            const PositionComponent before = *f.registry.get<PositionComponent>(wild);
            for (int i = 0; i < 60; ++i)
            {
                f.update();
                f.walk(wild);
                CHECK(std::abs(f.distance(wild) - f.tuning.reserveCircle) < 1.f);
            }
            const PositionComponent after = *f.registry.get<PositionComponent>(wild);
            CHECK(std::hypot(after.x - before.x, after.y - before.y) > 50.f); // 60 px along the arc
        }
    }

    TEST_CASE("one whose way round is blocked turns round, at most every half second")
    {
        Fixture f;
        const EntityID wild = f.reserve(114.f); // at (130, 0), on its circle
        f.registry.add<VelocityComponent>(wild, 0.f, 60.f);
        for (int i = 0; i < 5; ++i)
            f.update(); // it gets on: the same way round
        CHECK(f.move(wild).y == doctest::Approx(1.f));

        f.registry.get<VelocityComponent>(wild)->vy = 0.f; // MovementSystem: that axis is blocked
        f.update();
        CHECK(f.move(wild).y == doctest::Approx(-1.f));
        int steps = 0;
        while (f.move(wild).y < 0.f && steps < 60) // blocked that way too
        {
            f.update();
            ++steps;
        }
        CHECK(steps >= 29);
        CHECK(steps <= 32);
    }

    TEST_CASE("blocked only on the way in it slides on round the obstacle")
    {
        Fixture f;
        const EntityID wild = f.reserve(384.f); // at (400, 0), far outside its circle
        f.registry.add<VelocityComponent>(wild, 0.f, 20.f); // x is blocked, y is free
        for (int i = 0; i < 60; ++i)
        {
            f.update();
            CHECK(f.move(wild).x < 0.f);
            CHECK(f.move(wild).y > 0.f);
        }
    }

    TEST_CASE("standing still while hurt isn't taken for a blocked way")
    {
        Fixture f;
        const EntityID a = f.opponent(300.f, 200.f);
        const EntityID b = f.opponent(74.f); // at (90, 0), on its circle
        f.registry.add<ActionComponent>(b);
        f.registry.add<VelocityComponent>(b, 0.f, 60.f);
        f.update();
        REQUIRE(f.is<AIApproaching>(a));
        REQUIRE(f.move(b).y > 0.f);

        f.registry.get<ActionComponent>(b)->state = Hurt{0.2f};
        f.registry.get<VelocityComponent>(b)->vy = 0.f;
        f.update();
        f.registry.get<ActionComponent>(b)->state = Ready{};
        f.update();
        CHECK(f.move(b).y > 0.f); // the same way round as before
    }

    TEST_CASE("the tuning comes from BattleConfig, its tiles in world px")
    {
        const BattleAISystem::Tuning tuning = BattleAISystem::tuningOf(BattleConfig{}, 128.f);
        CHECK(tuning.attackers == 1);
        CHECK(tuning.circle == doctest::Approx(160.f));
        CHECK(tuning.reserveCircle == doctest::Approx(256.f));
        CHECK(tuning.rest == engine::Range<float>{1.f, 1.5f});
    }
}

} // namespace pokemon_rpg
