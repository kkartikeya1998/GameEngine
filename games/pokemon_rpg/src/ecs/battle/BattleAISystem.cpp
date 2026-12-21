#include "pokemon_rpg/ecs/battle/BattleAISystem.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <variant>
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
#include "pokemon_rpg/ecs/battle/HitShape.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/MovePath.h"
#include "pokemon_rpg/ecs/battle/ReserveComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/world/Volume.h"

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

    // How far a body reaches from its middle, whichever way it is met: half its box's diagonal.
    float radiusOf(const AABB &box) { return std::hypot(box.width, box.height) / 2.f; }

    float dot(Vec2f a, Vec2f b) { return a.x * b.x + a.y * b.y; }

    // Asks to move along `dir` (a unit vector, or zero to stand): AIMovement
    // moves it at its speed and writes its gait.
    void walk(Registry &registry, EntityID id, Vec2f dir)
    {
        if (auto *intent = registry.get<ActorIntentComponent>(id))
            intent->move = dir;
    }

    void stand(Registry &registry, EntityID id) { walk(registry, id, {0.f, 0.f}); }

    bool hasTurn(const BattleAIComponent &ai)
    {
        return std::holds_alternative<AIApproaching>(ai.state) || std::holds_alternative<AIAttacking>(ai.state);
    }

    // Whether an opponent can go for the move now. A new rule against a move belongs here.
    bool isAvailable(const CombatantComponent &combatant, const AIMove &move)
    {
        return combatant.cooldowns[move.slot] <= 0.f;
    }

    bool hasMove(const Registry &registry, const Member &member)
    {
        const CombatantComponent &combatant = *registry.get<CombatantComponent>(member.id); // a fighter has one
        return std::ranges::any_of(member.ai->moves, [&](const AIMove &move) { return isAvailable(combatant, move); });
    }

    // The available move it goes for next, an index into its moves, drawn by their weights
    // (D175); none without one. A single one isn't drawn. `givenUp` comes only if it is the
    // only one.
    std::optional<std::size_t> drawMove(const Registry &registry, const Member &member, Random &random,
                                        std::optional<std::size_t> givenUp = std::nullopt)
    {
        const std::vector<AIMove> &moves = member.ai->moves;
        const CombatantComponent &combatant = *registry.get<CombatantComponent>(member.id);
        std::vector<std::size_t> available;
        int total = 0;
        for (std::size_t i = 0; i < moves.size(); ++i)
            if (i != givenUp && isAvailable(combatant, moves[i]))
            {
                available.push_back(i);
                total += moves[i].weight;
            }
        if (available.empty())
            return givenUp && isAvailable(combatant, moves[*givenUp]) ? givenUp : std::nullopt;
        if (available.size() == 1)
            return available.front();
        int drawn = random.range(1, total);
        for (const std::size_t i : available)
            if ((drawn -= moves[i].weight) <= 0)
                return i;
        return available.back(); // unreachable: the weights add up to `total`
    }

    // A rest of its own length, spent standing or walking round the player either way.
    AIResting drawRest(const Tuning &tuning, Random &random)
    {
        AIResting rest;
        rest.left = random.uniform(tuning.rest.min, tuning.rest.max);
        const int way = random.range(0, 3); // half of the rests it stands
        rest.way = way == 2 ? 1.f : way == 3 ? -1.f : 0.f;
        return rest;
    }

    // Leaves a state that is over. `contested`: more opponents fight than may attack.
    void advance(const Registry &registry, const Member &member, bool contested, const Tuning &tuning, Random &random,
                 float dt)
    {
        BattleAIComponent &ai = *member.ai;
        const bool usesMove = ActorAction::usingMove(registry.get<ActionComponent>(member.id)) != nullptr;
        if (usesMove)
            ai.state = AIAttacking{};
        else if (auto *waiting = std::get_if<AIWaiting>(&ai.state))
            waiting->time += dt;
        else if (auto *approaching = std::get_if<AIApproaching>(&ai.state))
        {
            approaching->time += dt;
            if (contested && approaching->time >= TURN_LIMIT)
                ai.state = AIWaiting{}; // it can't get there: the next one tries
        }
        else if (std::holds_alternative<AIAttacking>(ai.state))
            ai.state = drawRest(tuning, random); // its move is over, or a hit cut it short
        else if (auto *resting = std::get_if<AIResting>(&ai.state))
        {
            resting->left -= dt;
            if (resting->left <= 0.f && hasMove(registry, member))
                ai.state = AIWaiting{};
        }
    }

    // Moves every state on, then gives the free turns away. `fighters` are in roster order.
    void takeTurns(const Registry &registry, const std::vector<Member> &fighters, const Tuning &tuning, Random &random,
                   float dt)
    {
        std::vector<Member> able; // in roster order too
        std::ranges::copy_if(fighters, std::back_inserter(able),
                             [](const Member &member) { return !member.ai->moves.empty(); });
        for (const Member &member : able)
            advance(registry, member, able.size() > tuning.attackers, tuning, random, dt);

        auto turns = static_cast<std::size_t>(
            std::ranges::count_if(able, [](const Member &member) { return hasTurn(*member.ai); }));
        for (; turns < tuning.attackers; ++turns)
        {
            const Member *next = nullptr;
            float longest = 0.f;
            for (const Member &member : able)
            {
                const auto *waiting = std::get_if<AIWaiting>(&member.ai->state);
                if (waiting && (!next || waiting->time > longest) && hasMove(registry, member))
                {
                    next = &member; // a tie keeps the earlier one in the roster
                    longest = waiting->time;
                }
            }
            if (!next)
                return; // the others attack or rest
            next->ai->state = AIApproaching{*drawMove(registry, *next, random)}; // it has one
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

    // Goes round `centre` at `radius`, and towards that circle when off it; without a radius
    // at the distance it is at. `way` (1 or -1) turns when something is in its way.
    void circle(Registry &registry, EntityID id, BattleAIComponent &ai, float &way, Vec2f centre,
                std::optional<float> radius, float dt)
    {
        const std::optional<AABB> box = boxOf(registry, id);
        if (!box)
            return;
        const Vec2f away = centreOf(*box) - centre;
        const float distance = std::sqrt(dot(away, away));
        const Vec2f out = distance > 1e-4f ? away * (1.f / distance) : Vec2f{1.f, 0.f};
        const Vec2f clockwise{-out.y, out.x}; // on the screen, as y points down

        ai.sideRest = std::max(0.f, ai.sideRest - dt);
        if (ai.circling && ai.sideRest <= 0.f && isBlocked(registry, id, clockwise * way))
        {
            way = -way;
            ai.sideRest = SIDE_REST;
        }
        ai.circling = true;

        const float radial = radius && *radius > 0.f
                                 ? std::clamp((*radius - distance) / (*radius * CIRCLE_BAND), -MAX_RADIAL, MAX_RADIAL)
                                 : 0.f;
        const float round = std::sqrt(1.f - radial * radial) * way;
        walk(registry, id, out * radial + clockwise * round);
    }

    // What every opponent's step needs to know.
    struct Scene
    {
        Registry &registry;
        const INavigationQuery &navigation;
        const SpatialIndex &spatial;
        AABB playerBox;
        Vec2f playerVelocity;
        const Tuning &tuning;
        Random &random;
        float dt;
    };

    // px/s; zero while something other than its legs moves the player, or nothing does.
    Vec2f walkingVelocity(const Registry &registry, EntityID player)
    {
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, player);
        const auto *velocity = registry.get<VelocityComponent>(player);
        if (!velocity || constraints.motionDriven || constraints.moveLocked)
            return {0.f, 0.f};
        return {velocity->vx, velocity->vy};
    }

    // Whether the move, used now from `box` at the middle of `target`, touches it.
    bool isInReach(const AIMove &move, const AABB &box, const AABB &target)
    {
        const Vec2f from = centreOf(box);
        const Vec2f dir = MoveMotionSystem::directionTo(from, centreOf(target), {0.f, 0.f});
        const Vec2f way = dir * (move.range * REACH_FRACTION);
        const auto squareTouches = [&](Vec2f start, float size)
        {
            const AABB front{start.x - size / 2.f, start.y - size / 2.f, size, size};
            return MoveMotionSystem::sweepEntry(front, way, target) >= 0.f;
        };
        switch (move.kind)
        {
        case AIMove::Kind::Dash: return MoveMotionSystem::sweepEntry(box, way, target) >= 0.f;
        case AIMove::Kind::Wave: // all it passes over on its way
            return HitShape::convexOverlaps(
                HitShape::boxTowards(from, dir, move.depth + move.range * REACH_FRACTION, move.size), target);
        case AIMove::Kind::Projectile: return squareTouches(from, move.size);
        case AIMove::Kind::Cone: // its axis, from the edge of the user's box
            return squareTouches({from.x + dir.x * box.width / 2.f, from.y + dir.y * box.height / 2.f}, 0.f);
        case AIMove::Kind::BurstAt: return squareTouches(from, 0.f);
        case AIMove::Kind::BurstAround: return HitShape::ellipseOverlaps(from, move.radii * REACH_FRACTION, target);
        }
        return false;
    }

    // Whether neither a wall nor a prop keeps the move from getting from `from` to `to`.
    bool isWayClear(const Scene &scene, EntityID id, const AIMove &move, Vec2f from, Vec2f to)
    {
        if (move.kind == AIMove::Kind::Dash || move.kind == AIMove::Kind::Wave)
            return true;
        const auto *elevation = scene.registry.get<ElevationComponent>(id);
        const float z = elevation ? elevation->z : 0.f;
        return MovePath::isClear(scene.registry, scene.navigation, scene.spatial, ZSpan{z + move.bottom, z + move.top},
                                 from, to);
    }

    // How far the player walks until the move, pressed now at `from`, gets to them.
    Vec2f leadOf(const Scene &scene, const AIMove &move, Vec2f from)
    {
        const Vec2f middle = centreOf(scene.playerBox);
        Vec2f lead{0.f, 0.f};
        for (int i = 0; i < 4; ++i) // closer each time, as the move is faster than the player
        {
            const Vec2f way = middle + lead - from;
            const float flight = move.speed > 0.f ? std::sqrt(dot(way, way)) / move.speed : 0.f;
            lead = scene.playerVelocity * (move.delay + flight);
        }
        return lead;
    }

    // The player's box where the move is aimed: where it is, or where it will be.
    AABB targetOf(const Scene &scene, EntityID id, const BattleAIComponent &ai, const AIMove &move, Vec2f from)
    {
        if (!ai.aimsAhead || (move.kind != AIMove::Kind::Projectile && move.kind != AIMove::Kind::BurstAt))
            return scene.playerBox;
        const Vec2f lead = leadOf(scene, move, from);
        AABB ahead = scene.playerBox;
        ahead.x += lead.x;
        ahead.y += lead.y;
        const bool pastUser = dot(centreOf(ahead) - from, centreOf(scene.playerBox) - from) <= 0.f;
        return pastUser || !isWayClear(scene, id, move, from, centreOf(ahead)) ? scene.playerBox : ahead;
    }

    // Closes in until its move reaches the player, then attacks: in every step until the
    // move has begun, as BattleDirector may refuse one for a moment.
    void approach(const Scene &scene, const Member &member, AIApproaching &state, const AABB &box)
    {
        const EntityID id = member.id;
        BattleAIComponent &ai = *member.ai;
        const AIMove &move = ai.moves[state.move];
        const Vec2f from = centreOf(box);
        const AABB target = targetOf(scene, id, ai, move, from);
        const Vec2f aim = centreOf(target);
        const bool reaches = isInReach(move, box, target);
        state.outOfReach = reaches ? 0.f : state.outOfReach + scene.dt;
        if (reaches && isWayClear(scene, id, move, from, aim))
        {
            stand(scene.registry, id);
            if (auto *intent = scene.registry.get<ActorIntentComponent>(id))
                intent->attack = AttackRequest{move.slot, aim};
            return;
        }
        walk(scene.registry, id, MoveMotionSystem::directionTo(from, centreOf(scene.playerBox), {0.f, 0.f}));
        if (state.outOfReach >= CHOICE_LIMIT)
            if (const std::optional<std::size_t> next = drawMove(scene.registry, member, scene.random, state.move))
                ai.state = AIApproaching{*next}; // ends `state`
    }

    // How far a waiting opponent's middle stays from the player's: Tuning::circle between
    // the two bodies, but no farther out than the reserves (D209).
    float waitingRadius(const Scene &scene, const AABB &box)
    {
        return std::min(scene.tuning.circle + radiusOf(box) + radiusOf(scene.playerBox), scene.tuning.reserveCircle);
    }

    void steer(const Scene &scene, const Member &member)
    {
        Registry &registry = scene.registry;
        const EntityID id = member.id;
        BattleAIComponent &ai = *member.ai;
        const bool circled = ai.circling;
        ai.circling = false; // circle sets it again
        if (const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
            constraints.motionDriven || constraints.moveLocked)
            return; // mid-dash (MoveMotionSystem moves it and faces it) or hurt (it stands)
        if (ActorAction::usingMove(registry.get<ActionComponent>(id)))
        {
            stand(registry, id); // its tell, or its jet: it could walk, but then nobody could step out of its way
            return;
        }
        const std::optional<AABB> box = boxOf(registry, id);
        const Vec2f centre = centreOf(scene.playerBox);
        ai.circling = circled;
        if (auto *waiting = std::get_if<AIWaiting>(&ai.state); waiting && box && !ai.moves.empty())
        {
            circle(registry, id, ai, ai.side, centre, waitingRadius(scene, *box), scene.dt);
            return;
        }
        if (auto *resting = std::get_if<AIResting>(&ai.state); resting && resting->way != 0.f)
        {
            circle(registry, id, ai, resting->way, centre, std::nullopt, scene.dt);
            return;
        }
        ai.circling = false;
        if (auto *approaching = std::get_if<AIApproaching>(&ai.state); approaching && box)
            approach(scene, member, *approaching, *box);
        else
            stand(registry, id); // a rest, or it knows no move: nothing to close in for
    }
}

Tuning tuningOf(const BattleConfig &config, float tileSize)
{
    return Tuning{static_cast<std::size_t>(std::max(config.attackers, 1)), config.circle * tileSize,
                  config.reserveCircle * tileSize, config.rest};
}

void update(Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial, EntityID player,
            const Tuning &tuning, Random &random, float dt)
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

    takeTurns(registry, fighters, tuning, random, dt);
    const Scene scene{registry, navigation, spatial, *playerBox, walkingVelocity(registry, player), tuning, random, dt};
    for (const Member &member : fighters)
        steer(scene, member);
    for (const Member &member : reserves)
        circle(registry, member.id, *member.ai, member.ai->side, centreOf(*playerBox), tuning.reserveCircle, dt);
}
} // namespace BattleAISystem

} // namespace pokemon_rpg
