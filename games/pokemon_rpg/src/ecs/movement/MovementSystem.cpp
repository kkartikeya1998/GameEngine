#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include <cmath>

#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;

namespace MovementSystem
{

    void update(Registry &registry, EntityID id, const INavigationQuery &navigation, const VerticalMotion::Jump &jump,
                float dt, const PlayerControlComponent *input)
    {
        auto *position = registry.get<PositionComponent>(id);
        auto *velocity = registry.get<VelocityComponent>(id);
        auto *direction = registry.get<DirectionComponent>(id);
        auto *state = registry.get<MovementStateComponent>(id);
        auto *capability = registry.get<MovementCapabilityComponent>(id);

        if (!position || !velocity || !direction || !state)
            return;
        if (ActorRules::constraintsOf(registry, id).motionDriven)
            return; // its action moves it (MoveMotionSystem moves a dashing entity)

        // Only components of this entity are read and written below, so the
        // pointers stay valid (nothing is added or removed).
        auto *elevation = registry.get<ElevationComponent>(id);
        if (elevation && input)
            VerticalMotion::takeOff(*elevation, jump, input->jumpRequested);
        const float z = elevation ? elevation->z : 0.f;

        Traversal allowedModes = capability ? capability->flags : Traversal::Walking;

        bool sprintRequested = false;

        if (input)
        {
            auto *movement = registry.get<FreeMovementComponent>(id);
            if (!movement)
                return;

            sprintRequested = input->sprinting;
            float effectiveSpeed = movement->speed * (sprintRequested ? movement->sprintMultiplier : 1.f);

            Vec2f move = input->move;

            float lengthSq = move.x * move.x + move.y * move.y;

            if (lengthSq > 1.f)
            {
                float invLength = 1.f / std::sqrt(lengthSq);
                move *= invLength;
            }

            velocity->vx = move.x * effectiveSpeed;
            velocity->vy = move.y * effectiveSpeed;
        }

        auto *collision = registry.get<CollisionComponent>(id);
        bool moved = false;

        if (velocity->vx != 0.f)
        {
            float dx = velocity->vx * dt;
            const Volume testX = CollisionQuery::volumeOf(collision, position->x + dx, position->y, z);
            if (!navigation.isBlocked(testX, id) && navigation.inBounds(testX.footprint) &&
                navigation.isPassable(testX.footprint, allowedModes))
            {
                position->x += dx;
                moved = true;
            }
            else if (input)
                velocity->vx = 0.f;
        }

        if (velocity->vy != 0.f)
        {
            float dy = velocity->vy * dt;
            const Volume testY = CollisionQuery::volumeOf(collision, position->x, position->y + dy, z);
            if (!navigation.isBlocked(testY, id) && navigation.inBounds(testY.footprint) &&
                navigation.isPassable(testY.footprint, allowedModes))
            {
                position->y += dy;
                moved = true;
            }
            else if (input)
                velocity->vy = 0.f;
        }

        if (elevation)
        {
            const Floor floor = navigation.floorUnder(CollisionQuery::volumeOf(collision, position->x, position->y, z), id);
            VerticalMotion::step(*elevation, jump, floor, dt);
        }

        if (input)
        {
            state->current = !moved ? MovementState::Idle
                                    : (sprintRequested ? MovementState::Sprinting : MovementState::Walking);
        }
    }
}

} // namespace pokemon_rpg
