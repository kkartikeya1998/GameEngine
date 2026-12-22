#include "pokemon_rpg/ecs/battle/ConeSystem.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/ecs/battle/AreaHits.h"
#include "pokemon_rpg/ecs/battle/CastWindup.h"
#include "pokemon_rpg/ecs/battle/ConeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationQuery.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::SpatialIndex;
using engine::Vec2f;
using engine::Volume;
namespace Shapes = engine::Shapes;

namespace ConeSystem
{
namespace
{
    float lengthOf(const ConeComponent &cone) { return std::min(cone.shape.range, cone.shape.speed * cone.age); }

    // The edge of the user's footprint on the way the jet goes.
    Vec2f tipOf(const CollisionComponent *collision, Vec2f centre, Vec2f dir)
    {
        return collision ? Vec2f{centre.x + dir.x * collision->width / 2.f, centre.y + dir.y * collision->height / 2.f}
                         : centre;
    }

    // The action whose jet it is, if that still blows.
    ActionComponent *blowingAction(Registry &registry, const ConeComponent &cone)
    {
        if (!registry.alive(cone.attacker) || !registry.has<CombatantComponent>(cone.attacker) ||
            !registry.has<PositionComponent>(cone.attacker))
            return nullptr;
        auto *action = registry.get<ActionComponent>(cone.attacker);
        const auto *state = ActorAction::motion<ConeState>(action);
        return state && state->blowing ? action : nullptr;
    }

    // Runs the windups down and turns everyone who blows to its aim; who starts in this step.
    std::vector<ConeComponent> cast(Registry &registry, float dt)
    {
        std::vector<ConeComponent> released;
        registry.each<ActionComponent>([&](EntityID id, ActionComponent &action)
        {
            auto *state = ActorAction::motion<ConeState>(&action);
            if (!state)
                return;
            const std::optional<CastRelease> user = aimCast(registry, id, action, *state);
            if (!user || state->blowing)
                return;
            state->windup -= dt;
            if (state->windup > 0.f)
                return;
            state->blowing = true;
            const float range = state->shape.range;
            if (state->aim && std::hypot(state->aim->x - user->centre.x, state->aim->y - user->centre.y) < range)
                state->aim = Vec2f{user->centre.x + state->dir.x * range, user->centre.y + state->dir.y * range};
            ConeComponent cone;
            cone.attacker = id;
            cone.side = user->side;
            cone.move = user->move;
            cone.shape = state->shape;
            released.push_back(std::move(cone));
        });
        return released;
    }

    // Goes with its user and hits; false when it is over.
    bool advance(Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
                 std::vector<MoveHit> &hits, ConeComponent &cone, PositionComponent &pos, float dt)
    {
        ActionComponent *action = blowingAction(registry, cone);
        if (!action)
            return false;
        const auto *collision = registry.get<CollisionComponent>(cone.attacker);
        const Vec2f centre = MoveMotionSystem::centreOf(collision, *registry.get<PositionComponent>(cone.attacker));
        cone.z = ElevationQuery::zOf(registry, cone.attacker);
        cone.dir = ActorAction::motion<ConeState>(action)->dir;
        const Vec2f tip = tipOf(collision, centre, cone.dir);
        pos = PositionComponent{tip.x, tip.y};
        cone.age += dt;
        const Shapes::Triangle jet = triangleOf(tip, cone);
        AreaHits::collect(registry, navigation, spatial, cone, cone.shape.height, centre, hits,
                          [&jet](EntityID, const Volume &target)
                          { return Shapes::convexOverlaps(jet, target.footprint); });
        if (cone.age < cone.shape.duration)
            return true;
        ActorAction::finish(*action);
        return false;
    }

    // Destroys the cone; one that had come all the way out leaves its ConeEndComponent.
    void end(Registry &registry, EntityID id)
    {
        const auto &cone = *registry.get<ConeComponent>(id);
        const bool out = lengthOf(cone) >= cone.shape.range;
        const ConeEndComponent end{cone.attacker, cone.move, cone.dir, cone.shape, cone.z};
        const PositionComponent at = *registry.get<PositionComponent>(id);
        registry.destroy(id);
        if (!out)
            return;
        const EntityID mark = registry.create();
        registry.add<PositionComponent>(mark, at);
        registry.add<ConeEndComponent>(mark, end);
    }
}

Shapes::Triangle triangleOf(Vec2f tip, const ConeComponent &cone)
{
    const float length = lengthOf(cone);
    const float half = cone.shape.width / 2.f * length / cone.shape.range;
    const Vec2f front{tip.x + cone.dir.x * length, tip.y + cone.dir.y * length};
    return {tip, Vec2f{front.x - cone.dir.y * half, front.y + cone.dir.x * half},
            Vec2f{front.x + cone.dir.y * half, front.y - cone.dir.x * half}};
}

void update(Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
            std::vector<MoveHit> &hits, float dt)
{
    // Created after the walk over the actions, which may not add components.
    for (ConeComponent &cone : cast(registry, dt))
    {
        const EntityID id = registry.create();
        registry.add<PositionComponent>(id); // advance puts it in its place
        registry.add<ConeComponent>(id, std::move(cone));
    }

    std::vector<EntityID> over;
    registry.each<ConeComponent, PositionComponent>([&](EntityID id, ConeComponent &cone, PositionComponent &pos)
    {
        if (!advance(registry, navigation, spatial, hits, cone, pos, dt))
            over.push_back(id);
    });
    for (const EntityID id : over)
        end(registry, id);
}

void endAbandoned(Registry &registry)
{
    for (const EntityID id : registry.collect<ConeComponent, PositionComponent>())
        if (!blowingAction(registry, *registry.get<ConeComponent>(id)))
            end(registry, id);
}
} // namespace ConeSystem

} // namespace pokemon_rpg
