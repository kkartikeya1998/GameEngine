#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include <cmath>

#include "pokemon_rpg/ecs/battle/DashComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;

namespace MovementSystem
{

    void update(Registry &registry, EntityID id, const INavigationQuery &navigation, float dt,
                const PlayerControlComponent *input)
    {
        auto *position = registry.get<PositionComponent>(id);
        auto *velocity = registry.get<VelocityComponent>(id);
        auto *direction = registry.get<DirectionComponent>(id);
        auto *state = registry.get<MovementStateComponent>(id);
        auto *capability = registry.get<MovementCapabilityComponent>(id);

        if (!position || !velocity || !direction || !state)
            return;
        if (registry.has<DashComponent>(id))
            return; // MoveMotionSystem moves a dashing entity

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
            AABB testX = collision ? collision->resolve(position->x + dx, position->y)
                                   : AABB{position->x + dx, position->y, 0.f, 0.f};
            if (!navigation.isBlocked(testX, id) && navigation.inBounds(testX) &&
                navigation.isPassable(testX, allowedModes))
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
            AABB testY = collision ? collision->resolve(position->x, position->y + dy)
                                   : AABB{position->x, position->y + dy, 0.f, 0.f};
            if (!navigation.isBlocked(testY, id) && navigation.inBounds(testY) &&
                navigation.isPassable(testY, allowedModes))
            {
                position->y += dy;
                moved = true;
            }
            else if (input)
                velocity->vy = 0.f;
        }

        if (input)
        {
            state->current = !moved ? MovementState::Idle
                                    : (sprintRequested ? MovementState::Sprinting : MovementState::Walking);
        }
    }
}

} // namespace pokemon_rpg
