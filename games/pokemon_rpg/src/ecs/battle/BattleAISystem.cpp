#include "pokemon_rpg/ecs/battle/BattleAISystem.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;

namespace BattleAISystem
{
namespace
{
    // One opponent; `ai` stays valid for the whole update, which adds and
    // removes nothing.
    struct Member
    {
        EntityID id;
        BattleAIComponent *ai;
    };

    // The entity's box: its collider, or a point at its position without one.
    std::optional<AABB> boxOf(const Registry &registry, EntityID id)
    {
        const auto *pos = registry.get<PositionComponent>(id);
        if (!pos)
            return std::nullopt;
        if (const auto *collision = registry.get<CollisionComponent>(id))
            return collision->resolve(pos->x, pos->y);
        return AABB{pos->x, pos->y, 0.f, 0.f};
    }

    Vec2f centreOf(const AABB &box) { return {box.x + box.width / 2.f, box.y + box.height / 2.f}; }

    float dot(Vec2f a, Vec2f b) { return a.x * b.x + a.y * b.y; }

    // Asks to move along `dir` (a unit vector, or zero to stand): AIMovement
    // moves it at its speed and writes its gait.
    void walk(Registry &registry, EntityID id, Vec2f dir)
    {
        if (auto *intent = registry.get<ActorIntentComponent>(id))
            intent->move = dir;
    }

    void stand(Registry &registry, EntityID id) { walk(registry, id, {0.f, 0.f}); }

    void setTurn(BattleAIComponent &ai, BattleTurn turn)
    {
        ai.turn = turn;
        ai.turnTime = 0.f;
        ai.struck = false;
    }

    // Ends the turns and the lingering that are over, then gives the free
    // turns away. `fighters` are in roster order.
    void takeTurns(const Registry &registry, const std::vector<Member> &fighters, const Tuning &tuning, float dt)
    {
        std::vector<Member> able; // in roster order too
        std::ranges::copy_if(fighters, std::back_inserter(able),
                             [](const Member &member) { return member.ai->preferredRange > 0.f; });
        if (able.size() <= tuning.attackers)
        {
            for (const Member &member : able)
                setTurn(*member.ai, BattleTurn::Attacking); // all of them, for as long as it stays so
            return;
        }

        std::size_t attacking = 0;
        for (const Member &member : able)
        {
            BattleAIComponent &ai = *member.ai;
            ai.turnTime += dt;
            if (ai.turn == BattleTurn::Attacking)
            {
                if (ActorAction::usingMove(registry.get<ActionComponent>(member.id)))
                    ai.struck = true;
                else if (ai.struck)
                    setTurn(ai, BattleTurn::Lingering); // its move is over, or a hit cut it short
                else if (ai.turnTime >= TURN_LIMIT)
                    setTurn(ai, BattleTurn::Waiting); // it can't get there: the next one tries
            }
            else if (ai.turn == BattleTurn::Lingering && ai.turnTime >= tuning.linger)
                setTurn(ai, BattleTurn::Waiting);
            if (ai.turn == BattleTurn::Attacking)
                ++attacking;
        }

        for (; attacking < tuning.attackers; ++attacking)
        {
            BattleAIComponent *next = nullptr;
            for (const Member &member : able)
                if (member.ai->turn == BattleTurn::Waiting && (!next || member.ai->turnTime > next->turnTime))
                    next = member.ai; // a tie keeps the earlier one in the roster
            if (!next)
                return; // the others attack or linger
            setTurn(*next, BattleTurn::Attacking);
        }
    }

    // Whether something stopped `id` on its way along `round`: of what it asked
    // for in the last step (its intent, still there), less than half the way
    // round is left without the axes MovementSystem zeroed as blocked (D98).
    bool isBlocked(const Registry &registry, EntityID id, Vec2f round)
    {
        const auto *intent = registry.get<ActorIntentComponent>(id);
        const auto *velocity = registry.get<VelocityComponent>(id);
        if (!intent || !velocity)
            return false;
        const Vec2f asked = intent->move;
        const Vec2f got{velocity->vx == 0.f ? 0.f : asked.x, velocity->vy == 0.f ? 0.f : asked.y};
        const float wanted = dot(asked, round);
        return wanted > 1e-3f && dot(got, round) < 0.5f * wanted;
    }

    // Flies round `centre` at `radius`, and towards that circle when off it.
    void circle(Registry &registry, EntityID id, BattleAIComponent &ai, Vec2f centre, float radius, float dt)
    {
        const std::optional<AABB> box = boxOf(registry, id);
        if (!box)
            return;
        const Vec2f away = centreOf(*box) - centre;
        const float distance = std::sqrt(dot(away, away));
        const Vec2f out = distance > 1e-4f ? away * (1.f / distance) : Vec2f{1.f, 0.f};
        const Vec2f clockwise{-out.y, out.x}; // on the screen, as y points down

        ai.sideRest = std::max(0.f, ai.sideRest - dt);
        if (ai.circling && ai.sideRest <= 0.f && isBlocked(registry, id, clockwise * ai.side))
        {
            ai.side = -ai.side;
            ai.sideRest = SIDE_REST;
        }
        ai.circling = true;

        const float radial =
            radius > 0.f ? std::clamp((radius - distance) / (radius * CIRCLE_BAND), -MAX_RADIAL, MAX_RADIAL) : 0.f;
        const float round = std::sqrt(1.f - radial * radial) * ai.side;
        walk(registry, id, out * radial + clockwise * round);
    }

    // On its turn: closes in, then attacks. What a single opponent does all the time.
    void attack(Registry &registry, EntityID id, BattleAIComponent &ai, float cooldown, const AABB &box,
                const AABB &playerBox, Random &random)
    {
        const Vec2f aim = centreOf(playerBox);
        const Vec2f from = centreOf(box);
        const Vec2f toAim{aim.x - from.x, aim.y - from.y};
        const float length = std::sqrt(toAim.x * toAim.x + toAim.y * toAim.y);
        const Vec2f dir = length > 1e-4f ? Vec2f{toAim.x / length, toAim.y / length} : Vec2f{0.f, 0.f};
        const float reach = ai.preferredRange * REACH_FRACTION;
        const float t = MoveMotionSystem::sweepEntry(box, {dir.x * reach, dir.y * reach}, playerBox);
        if (t < 0.f)
        {
            walk(registry, id, dir);
            return;
        }

        stand(registry, id);
        if (cooldown > 0.f || ai.thinkTimer > 0.f)
            return;
        if (auto *intent = registry.get<ActorIntentComponent>(id))
            intent->attack = AttackRequest{0, aim};
        ai.thinkTimer = static_cast<float>(random.range(0, JITTER_MS)) / 1000.f;
    }

    void steer(Registry &registry, const Member &member, const AABB &playerBox, const Tuning &tuning, Random &random,
               float dt)
    {
        const EntityID id = member.id;
        BattleAIComponent &ai = *member.ai;
        const bool circled = ai.circling;
        ai.circling = false; // circle sets it again
        if (const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
            constraints.motionDriven || constraints.moveLocked)
            return; // mid-dash (MoveMotionSystem moves it and faces it) or hurt (it stands)
        if (ActorAction::usingMove(registry.get<ActionComponent>(id)))
        {
            stand(registry, id); // its tell: it could walk, but then nobody could step out of its way
            return;
        }
        const float cooldown = registry.get<CombatantComponent>(id)->cooldown; // a fighter has one
        if (cooldown <= 0.f)
            ai.thinkTimer = std::max(0.f, ai.thinkTimer - dt);
        const std::optional<AABB> box = boxOf(registry, id);
        if (!box || ai.preferredRange <= 0.f || ai.turn == BattleTurn::Lingering)
        {
            stand(registry, id); // no reach: nothing to close to
            return;
        }
        if (ai.turn == BattleTurn::Waiting)
        {
            ai.circling = circled;
            circle(registry, id, ai, centreOf(playerBox), tuning.circle, dt);
            return;
        }
        attack(registry, id, ai, cooldown, *box, playerBox, random);
    }
}

Tuning tuningOf(const BattleConfig &config, float tileSize)
{
    return Tuning{static_cast<std::size_t>(std::max(config.attackers, 1)), config.circle * tileSize,
                  config.reserveCircle * tileSize, config.linger};
}

void update(Registry &registry, EntityID player, const Tuning &tuning, Random &random, float dt)
{
    if (!registry.alive(player) || !registry.has<CombatantComponent>(player))
        return; // no battle: the director removes BattleAIComponent at the end anyway
    const std::optional<AABB> playerBox = boxOf(registry, player);
    if (!playerBox)
        return;

    std::vector<Member> fighters;
    std::vector<Member> reserves;
    registry.each<BattleAIComponent>([&](EntityID id, BattleAIComponent &ai)
    {
        if (id == player)
            return;
        if (registry.has<CombatantComponent>(id))
            fighters.push_back({id, &ai});
        else if (registry.has<ReserveComponent>(id))
            reserves.push_back({id, &ai});
    });
    std::ranges::stable_sort(fighters, {}, [](const Member &member) { return member.ai->order; });

    takeTurns(registry, fighters, tuning, dt);
    for (const Member &member : fighters)
        steer(registry, member, *playerBox, tuning, random, dt);
    for (const Member &member : reserves)
        circle(registry, member.id, *member.ai, centreOf(*playerBox), tuning.reserveCircle, dt);
}
} // namespace BattleAISystem

} // namespace pokemon_rpg
