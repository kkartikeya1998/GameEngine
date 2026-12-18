#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorAction.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"
#include "pokemon_rpg/ecs/battle/DashState.h"
#include "pokemon_rpg/ecs/battle/MoveHit.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionRules.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;
using engine::VelocityComponent;

namespace
{
    constexpr float kInf = std::numeric_limits<float>::infinity();
    // How far short of a contact a dash stops when the exact contact point overlaps a solid target (world px).
    constexpr float kContactSlack = 0.01f;

    // Entry and exit times on one axis: [a, a + aSize] moving by d against [b, b + bSize].
    bool axisTimes(float a, float aSize, float d, float b, float bSize, float &enter, float &exit)
    {
        if (d > 0.f)
        {
            enter = (b - (a + aSize)) / d;
            exit = (b + bSize - a) / d;
        }
        else if (d < 0.f)
        {
            enter = (b + bSize - a) / d;
            exit = (b - (a + aSize)) / d;
        }
        else
        {
            if (!(a < b + bSize && a + aSize > b))
                return false; // never overlaps on this axis
            enter = -kInf;
            exit = kInf;
        }
        return true;
    }

    AABB moved(const AABB &box, Vec2f delta) { return AABB{box.x + delta.x, box.y + delta.y, box.width, box.height}; }

    // The box covering `box` and `box` moved by delta.
    AABB swept(const AABB &box, Vec2f delta)
    {
        return AABB{std::min(box.x, box.x + delta.x), std::min(box.y, box.y + delta.y), box.width + std::abs(delta.x),
                    box.height + std::abs(delta.y)};
    }

    // The entity's box at (x, y): its collider, or a point without one.
    AABB boxAt(const CollisionComponent *collision, float x, float y)
    {
        return collision ? collision->resolve(x, y) : AABB{x, y, 0.f, 0.f};
    }

    void reindex(SpatialIndex &spatial, const CollisionComponent *collision, EntityID id, const PositionComponent &pos)
    {
        if (collision)
            spatial.insert(id, collision->resolve(pos.x, pos.y));
    }

    // Faces along the dash. Only entities MovementSystem moves: VelocityIntegration moves the others by velocity.
    void face(Registry &registry, EntityID id, Vec2f velocity)
    {
        if (!registry.has<MovementStateComponent>(id))
            return;
        if (auto *v = registry.get<VelocityComponent>(id))
        {
            v->vx = velocity.x;
            v->vy = velocity.y;
        }
    }

    // The dasher is at `at`, re-indexed and stopped.
    void placeStopped(Registry &registry, SpatialIndex &spatial, EntityID id, PositionComponent &pos, Vec2f at)
    {
        pos.x = at.x;
        pos.y = at.y;
        reindex(spatial, registry.get<CollisionComponent>(id), id, pos);
        face(registry, id, {0.f, 0.f});
    }

    // The dash is over: at the origin, stopped, the action finished (Ready).
    // `origin` is a copy: finishing destroys the DashState.
    void endDash(Registry &registry, SpatialIndex &spatial, EntityID id, PositionComponent &pos,
                 ActionComponent &action, Vec2f origin)
    {
        placeStopped(registry, spatial, id, pos, origin);
        ActorAction::finish(action);
    }

    // An entity's z: its ElevationComponent's, or 0 without one.
    float zOf(const Registry &registry, EntityID id)
    {
        const auto *elevation = registry.get<ElevationComponent>(id);
        return elevation ? elevation->z : 0.f;
    }

    struct Contact
    {
        EntityID target;
        float t = kInf;
    };

    // The first opposing combatant `box` meets while moving by delta whose
    // span (at its z) overlaps `hitSpan`, the dash's reach above its feet. A
    // combatant above the reach isn't a contact: it blocks like any body.
    std::optional<Contact> firstContact(const Registry &registry, const SpatialIndex &spatial, EntityID self,
                                        BattleSide side, const AABB &box, Vec2f delta, const ZSpan &hitSpan)
    {
        std::optional<Contact> best;
        spatial.query(swept(box, delta), [&](EntityID other)
        {
            if (other == self)
                return false;
            const auto *combatant = registry.get<CombatantComponent>(other);
            const auto *otherPos = registry.get<PositionComponent>(other);
            const auto *otherBox = registry.get<CollisionComponent>(other);
            if (!combatant || combatant->side == side || !otherPos || !otherBox)
                return false;
            if (!CollisionQuery::spanOf(otherBox, zOf(registry, other)).overlaps(hitSpan))
                return false; // out of reach: jumped over the dash (D85)
            const float t = MoveMotionSystem::sweepEntry(box, delta, otherBox->resolve(otherPos->x, otherPos->y));
            if (t >= 0.f && (!best || t < best->t)) // ids come in ascending order: a tie keeps the lower
                best = Contact{other, t};
            return false;
        });
        return best;
    }

    // Whether the dasher's footprint `box`, with its collider's span at z, is on the map, on passable tiles
    // and in nobody's way, coming from `from`.
    bool isFree(const INavigationQuery &navigation, const AABB &from, const AABB &box, const CollisionComponent *collision, float z,
                EntityID self, Traversal modes)
    {
        return navigation.inBounds(box) && navigation.isPassable(box, modes) &&
               !navigation.isStepBlocked(Volume{from, CollisionQuery::spanOf(collision, z)},
                                         Volume{box, CollisionQuery::spanOf(collision, z)}, self);
    }

    void advanceOut(Registry &registry, const INavigationQuery &navigation, SpatialIndex &spatial,
                    std::vector<MoveHit> &hits, EntityID id, PositionComponent &pos, DashState &dash,
                    engine::AssetHandle<MoveMetadata> move, BattleSide side, float dt)
    {
        const auto *collision = registry.get<CollisionComponent>(id);
        const Traversal modes = LocomotionRules::profileOf(registry, id).passable;
        // A dasher is grounded or hovering (BattleDirector refuses a move in an arc), and
        // MovementSystem leaves its z alone while it dashes: the reach is measured from there (D114).
        const float z = zOf(registry, id);
        const ZSpan hitSpan{z, z + dash.reach};

        const float step = std::min(dash.speed * dt, dash.maxDistance - dash.travelled);
        // Half the smallest side, so a fast dash can't pass through a collider as thin as its own.
        const float subStep = collision ? std::max(0.5f, 0.5f * std::min(collision->width, collision->height)) : step;

        float done = 0.f;
        bool turn = false;
        while (done < step && !turn)
        {
            const float d = std::min(subStep, step - done);
            const Vec2f delta{dash.dir.x * d, dash.dir.y * d};
            const AABB from = boxAt(collision, pos.x, pos.y);

            std::optional<Contact> contact;
            if (collision)
                contact = firstContact(registry, spatial, id, side, from, delta, hitSpan);
            if (contact)
            {
                Vec2f at{pos.x + delta.x * contact->t, pos.y + delta.y * contact->t};
                // Already touching (t = 0) is a hit even though the boxes overlap.
                bool reached =
                    contact->t == 0.f || isFree(navigation, from, boxAt(collision, at.x, at.y), collision, z, id, modes);
                if (!reached)
                {
                    // A solid target blocks a box that rounding left overlapping it by a hair: stop a hair short.
                    const Vec2f shortOf{at.x - dash.dir.x * kContactSlack, at.y - dash.dir.y * kContactSlack};
                    if (isFree(navigation, from, boxAt(collision, shortOf.x, shortOf.y), collision, z, id, modes))
                    {
                        at = shortOf;
                        reached = true;
                    }
                }
                if (reached)
                {
                    pos.x = at.x;
                    pos.y = at.y;
                    dash.travelled += d * contact->t;
                    dash.hit = true;
                    hits.push_back(MoveHit{id, contact->target, move});
                }
                turn = true;
            }
            else if (!isFree(navigation, from, moved(from, delta), collision, z, id, modes))
                turn = true; // a wall, or a body out of reach: stop just before it, no hit
            else
            {
                pos.x += delta.x;
                pos.y += delta.y;
                done += d;
                dash.travelled += d;
            }
        }
        if (turn || dash.travelled >= dash.maxDistance - 1e-3f)
            dash.phase = DashPhase::Back;
        reindex(spatial, collision, id, pos);
    }
}

Vec2f MoveMotionSystem::centreOf(const CollisionComponent *collision, const PositionComponent &pos)
{
    const AABB box = boxAt(collision, pos.x, pos.y);
    return {box.x + box.width / 2.f, box.y + box.height / 2.f};
}

Vec2f MoveMotionSystem::directionTo(Vec2f from, Vec2f aim, Vec2f otherwise)
{
    const Vec2f to{aim.x - from.x, aim.y - from.y};
    const float length = std::sqrt(to.x * to.x + to.y * to.y);
    return length > 1e-4f ? Vec2f{to.x / length, to.y / length} : otherwise;
}

float MoveMotionSystem::sweepEntry(const AABB &a, Vec2f delta, const AABB &b)
{
    if (a.intersects(b))
        return 0.f;
    float enterX = 0.f, exitX = 0.f, enterY = 0.f, exitY = 0.f;
    if (!axisTimes(a.x, a.width, delta.x, b.x, b.width, enterX, exitX) ||
        !axisTimes(a.y, a.height, delta.y, b.y, b.height, enterY, exitY))
        return -1.f;
    const float enter = std::max(enterX, enterY);
    const float exit = std::min(exitX, exitY);
    if (enter < exit && enter >= 0.f && enter <= 1.f)
        return enter;
    return -1.f;
}

void MoveMotionSystem::update(Registry &registry, const INavigationQuery &navigation, SpatialIndex &spatial,
                              std::vector<MoveHit> &hits, float dt)
{
    // each: a dash adds and removes nothing; it ends by finishing the action (ActorAction).
    registry.each<ActionComponent>([&](EntityID id, ActionComponent &action)
    {
        auto *dash = ActorAction::motion<DashState>(&action);
        if (!dash)
            return;
        auto *pos = registry.get<PositionComponent>(id);
        if (!pos)
        {
            ActorAction::finish(action);
            return;
        }
        const auto *combatant = registry.get<CombatantComponent>(id);
        if (!combatant)
        {
            // A fallback: the director interrupts a dash when its battle ends
            // (D104), so only a combatant component removed by other code gets here.
            if (const std::optional<Vec2f> at = ActorAction::interrupt(action, InterruptReason::BattleEnded))
                placeStopped(registry, spatial, id, *pos, *at);
            return;
        }
        if (dash->phase == DashPhase::Windup)
        {
            // It may have walked since the last step (MovementSystem).
            dash->origin = {pos->x, pos->y};
            if (dash->aim)
                dash->dir = directionTo(centreOf(registry.get<CollisionComponent>(id), *pos), *dash->aim, dash->dir);
        }
        const Vec2f facing{dash->dir.x * dash->speed, dash->dir.y * dash->speed}; // on both legs: it backs off

        float outDt = dt;
        if (dash->phase == DashPhase::Windup)
        {
            dash->windup -= dt;
            if (dash->windup > 0.f)
            {
                face(registry, id, facing); // walks or stands, facing the aim
                return;
            }
            // The rush starts within this step, with what is left of it.
            outDt = -dash->windup;
            dash->windup = 0.f;
            dash->phase = DashPhase::Out;
        }

        if (dash->phase == DashPhase::Out)
        {
            advanceOut(registry, navigation, spatial, hits, id, *pos, *dash, ActorAction::usingMove(&action)->move,
                       combatant->side, outDt);
            face(registry, id, facing);
            return;
        }

        const Vec2f toOrigin{dash->origin.x - pos->x, dash->origin.y - pos->y};
        const float distance = std::sqrt(toOrigin.x * toOrigin.x + toOrigin.y * toOrigin.y);
        const float step = dash->speed * dt;
        if (distance <= step)
        {
            endDash(registry, spatial, id, *pos, action, dash->origin);
            return;
        }
        pos->x += toOrigin.x / distance * step;
        pos->y += toOrigin.y / distance * step;
        reindex(spatial, registry.get<CollisionComponent>(id), id, *pos);
        face(registry, id, facing);
    });
}

} // namespace pokemon_rpg
