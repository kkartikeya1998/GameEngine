#include "pokemon_rpg/ecs/battle/BattleAISystem.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"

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

namespace
{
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

    void walk(Registry &registry, EntityID id, Vec2f velocity, MovementState state)
    {
        if (auto *v = registry.get<VelocityComponent>(id))
        {
            v->vx = velocity.x;
            v->vy = velocity.y;
        }
        if (auto *moveState = registry.get<MovementStateComponent>(id))
            moveState->current = state;
    }

    void stand(Registry &registry, EntityID id) { walk(registry, id, {0.f, 0.f}, MovementState::Idle); }
}

void BattleAISystem::update(Registry &registry, EntityID player, Random &random, float dt)
{
    if (!registry.alive(player) || !registry.has<CombatantComponent>(player))
        return; // no battle: the director removes BattleAIComponent at the end anyway
    const std::optional<AABB> playerBox = boxOf(registry, player);
    if (!playerBox)
        return;
    const Vec2f aim = centreOf(*playerBox);

    // Reads and writes components only (no add/remove/destroy): each is safe.
    registry.each<BattleAIComponent, CombatantComponent>(
        [&](EntityID id, BattleAIComponent &ai, CombatantComponent &combatant)
        {
            if (id == player || ActorRules::constraintsOf(registry, id).motionDriven)
                return; // mid-dash: MoveMotionSystem moves it and faces it
            if (combatant.cooldown <= 0.f)
                ai.thinkTimer = std::max(0.f, ai.thinkTimer - dt);
            const std::optional<AABB> box = boxOf(registry, id);
            if (!box || ai.preferredRange <= 0.f)
            {
                stand(registry, id); // no reach: nothing to close to
                return;
            }

            const Vec2f from = centreOf(*box);
            const Vec2f toAim{aim.x - from.x, aim.y - from.y};
            const float length = std::sqrt(toAim.x * toAim.x + toAim.y * toAim.y);
            const Vec2f dir = length > 1e-4f ? Vec2f{toAim.x / length, toAim.y / length} : Vec2f{0.f, 0.f};
            const float reach = ai.preferredRange * REACH_FRACTION;
            const float t = MoveMotionSystem::sweepEntry(*box, {dir.x * reach, dir.y * reach}, *playerBox);
            if (t < 0.f)
            {
                walk(registry, id, {dir.x * ai.speed, dir.y * ai.speed},
                     ai.speed > 0.f ? MovementState::Walking : MovementState::Idle);
                return;
            }

            stand(registry, id);
            if (combatant.cooldown > 0.f || ai.thinkTimer > 0.f)
                return;
            combatant.intent = CombatIntent{true, 0, aim};
            ai.thinkTimer = static_cast<float>(random.range(0, JITTER_MS)) / 1000.f;
        });
}

} // namespace pokemon_rpg
