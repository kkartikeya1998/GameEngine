#include "pokemon_rpg/ecs/movement/MovementSystem.h"
#include <cmath>
#include <variant>

#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"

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
namespace
{
    // The intent's take-off or landing (D110), through LocomotionRules. A
    // landing is refused where a walker couldn't stand (water, off the map).
    void changeMode(LocomotionComponent &locomotion, LocomotionKind kind, const ElevationComponent *elevation,
                    const INavigationQuery &navigation, const CollisionComponent *collision,
                    const PositionComponent &position)
    {
        if (kind == LocomotionKind::OnFoot && std::holds_alternative<Flying>(locomotion.mode))
        {
            const AABB footprint = CollisionQuery::volumeOf(collision, position.x, position.y).footprint;
            if (!navigation.isPassable(footprint, LocomotionRules::profileOf(OnFoot{}).passable))
                return;
        }
        (void)LocomotionRules::request(locomotion, kind, !elevation || elevation->grounded()); // refused: nothing to do
    }
}

    void update(Registry &registry, EntityID id, const INavigationQuery &navigation, const VerticalMotion::Jump &jump,
                const VerticalMotion::Hover &hover, float dt)
    {
        auto *position = registry.get<PositionComponent>(id);
        auto *velocity = registry.get<VelocityComponent>(id);
        auto *direction = registry.get<DirectionComponent>(id);
        auto *state = registry.get<MovementStateComponent>(id);
        const auto *intent = registry.get<ActorIntentComponent>(id);
        const auto *movement = registry.get<FreeMovementComponent>(id);

        if (!position || !velocity || !direction || !state || !intent || !movement)
            return;
        const ActorConstraints constraints = ActorRules::constraintsOf(registry, id);
        if (constraints.motionDriven)
            return; // its action moves it (MoveMotionSystem moves a dashing entity)

        // Only components of this entity are read and written below, so the
        // pointers stay valid (nothing is added or removed).
        auto *elevation = registry.get<ElevationComponent>(id);
        auto *collision = registry.get<CollisionComponent>(id);
        auto *locomotion = registry.get<LocomotionComponent>(id);
        if (locomotion && intent->locomotion && !constraints.moveLocked) // a hurt one stays as it is
            changeMode(*locomotion, *intent->locomotion, elevation, navigation, collision, *position);

        // The profile after the change: a flyer that just took off doesn't jump.
        const LocomotionProfile profile = LocomotionRules::profileOf(registry, id);
        if (elevation && constraints.jumpAllowed && profile.jumpAllowed)
            VerticalMotion::takeOff(*elevation, jump, intent->jump); // else the press is dropped (hurt, flying)
        const float z = elevation ? elevation->z : 0.f;
        const Traversal allowedModes = profile.passable;

        const float speed = movement->speed * (intent->sprint ? movement->sprintMultiplier : 1.f);
        Vec2f move = constraints.moveLocked ? Vec2f{0.f, 0.f} : intent->move; // it stands (D105)
        const float lengthSq = move.x * move.x + move.y * move.y;
        if (lengthSq > 1.f)
            move *= 1.f / std::sqrt(lengthSq);
        velocity->vx = move.x * speed;
        velocity->vy = move.y * speed;

        bool moved = false;

        if (velocity->vx != 0.f)
        {
            const float dx = velocity->vx * dt;
            const Volume testX = CollisionQuery::volumeOf(collision, position->x + dx, position->y, z);
            const Volume here = CollisionQuery::volumeOf(collision, position->x, position->y, z);
            if (!navigation.isStepBlocked(here, testX, id) && navigation.inBounds(testX.footprint) &&
                navigation.isPassable(testX.footprint, allowedModes))
            {
                position->x += dx;
                moved = true;
            }
            else
                velocity->vx = 0.f; // blocked: faces along the free axis (D98)
        }

        if (velocity->vy != 0.f)
        {
            const float dy = velocity->vy * dt;
            const Volume testY = CollisionQuery::volumeOf(collision, position->x, position->y + dy, z);
            const Volume here = CollisionQuery::volumeOf(collision, position->x, position->y, z);
            if (!navigation.isStepBlocked(here, testY, id) && navigation.inBounds(testY.footprint) &&
                navigation.isPassable(testY.footprint, allowedModes))
            {
                position->y += dy;
                moved = true;
            }
            else
                velocity->vy = 0.f;
        }

        if (elevation)
        {
            const Floor floor = navigation.floorUnder(CollisionQuery::volumeOf(collision, position->x, position->y, z), id);
            if (profile.vertical == VerticalModel::Hover)
            {
                const float height = LocomotionRules::hoverHeightOf(registry, id, hover); // lower in a battle
                if (VerticalMotion::hover(*elevation, hover, height, floor, dt) && locomotion)
                    LocomotionRules::touchDown(*locomotion); // landed: on foot from the next step
            }
            else
                VerticalMotion::step(*elevation, jump, floor, dt);
        }

        state->current = !moved ? MovementState::Idle
                                : (intent->sprint ? MovementState::Sprinting : MovementState::Walking);
    }
}

} // namespace pokemon_rpg
