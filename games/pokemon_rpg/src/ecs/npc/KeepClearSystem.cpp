#include "pokemon_rpg/ecs/npc/KeepClearSystem.h"

#include <algorithm>
#include <cmath>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/BattleQuery.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace KeepClearSystem
{
namespace
{
    // From the very middle every way out is as long: down, as good as any.
    constexpr Vec2f kOutOfTheMiddle{0.f, 1.f};

    float lengthOf(Vec2f v) { return std::hypot(v.x, v.y); }

    // `move` of one at `fromCentre` (from the circle's middle), outside, without what would take it in.
    Vec2f keptOut(Vec2f move, Vec2f fromCentre, float radius, float stepLength)
    {
        const Vec2f step = move * (stepLength / std::max(1.f, lengthOf(move))); // as MovementSystem scales it
        if (lengthOf(fromCentre + step) > radius)
            return move;
        const Vec2f out = fromCentre * (1.f / lengthOf(fromCentre));
        const float outwards = move.x * out.x + move.y * out.y; // below 0: it ends nearer than it is
        return move - out * std::min(outwards, 0.f);
    }
} // namespace

    void update(Registry &registry, Vec2f centre, float radius, float dt)
    {
        registry.each<WanderAIComponent, PositionComponent, ActorIntentComponent, FreeMovementComponent>(
            [&](EntityID id, const WanderAIComponent &ai, const PositionComponent &position,
                ActorIntentComponent &intent, const FreeMovementComponent &movement)
        {
            if (BattleQuery::inBattle(registry, id))
                return;
            const Vec2f fromCentre = Vec2f{position.x, position.y} - centre;
            const float distance = lengthOf(fromCentre);
            if (distance > radius)
                intent.move = keptOut(intent.move, fromCentre, radius, movement.speed * dt);
            else if (ai.state == CreatureState::Jumping ||
                     LocomotionRules::isLanding(registry.get<LocomotionComponent>(id)))
                intent.move = {0.f, 0.f};
            else
                intent.move = distance > 0.f ? fromCentre * (1.f / distance) : kOutOfTheMiddle;
        });
    }
} // namespace KeepClearSystem

} // namespace pokemon_rpg
