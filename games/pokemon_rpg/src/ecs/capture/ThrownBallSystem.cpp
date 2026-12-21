#include "pokemon_rpg/ecs/capture/ThrownBallSystem.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/MoveMotionSystem.h"
#include "pokemon_rpg/ecs/battle/MovePath.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/lifetime/LifetimeComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeSpot.h"
#include "pokemon_rpg/world/Volume.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FloatRect;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace ThrownBallSystem
{
namespace
{
    constexpr float kStep = 8.f;             // world px between two looks at what is in the way
    constexpr float kShortestFlight = 0.15f; // s: a throw at one's own feet is seen too
    constexpr float kReachTiles = 2.f;       // how far from where it came down it may lie, as a drop
    constexpr float kAimMarginTiles = 0.1f;  // a Pokemon's picture is wider than its box

    Vec2f along(Vec2f from, Vec2f to, float t) { return from + (to - from) * t; }

    float distance(Vec2f a, Vec2f b) { return std::hypot(b.x - a.x, b.y - a.y); }

    Vec2f middleOf(const AABB &box) { return {box.x + box.width / 2.f, box.y + box.height / 2.f}; }

    // How high the middle of a body is; one without a height is as tall as it is deep.
    float middleZ(const Volume &body)
    {
        const float top = body.span.top == kUnbounded ? body.span.bottom + body.footprint.height : body.span.top;
        return (body.span.bottom + top) / 2.f;
    }

    Volume bodyOf(const Registry &registry, EntityID id, const PositionComponent &pos)
    {
        const auto *elevation = registry.get<ElevationComponent>(id);
        return CollisionQuery::volumeOf(registry.get<CollisionComponent>(id), pos.x, pos.y,
                                        elevation ? elevation->z : 0.f);
    }

    // Calls fn(id, body) for every Pokemon (it has an elevation) but the thrower.
    template <typename Fn>
    void eachBody(const Registry &registry, EntityID thrower, Fn fn)
    {
        registry.each<ElevationComponent, PositionComponent, CollisionComponent>(
            [&](EntityID id, const ElevationComponent &, const PositionComponent &pos, const CollisionComponent &)
        {
            if (id != thrower)
                fn(id, bodyOf(registry, id, pos));
        });
    }

    // The body of the Pokemon whose picture is at `aim`, the foremost if there are several.
    std::optional<Volume> aimedAt(const Registry &registry, EntityID thrower, Vec2f aim, float margin)
    {
        std::optional<Volume> best;
        eachBody(registry, thrower, [&](EntityID, const Volume &body)
        {
            const AABB &box = body.footprint;
            const float front = box.y + box.height;
            const float top = 2.f * middleZ(body) - body.span.bottom;
            if (aim.x < box.x - margin || aim.x > box.x + box.width + margin || aim.y < box.y - top - margin ||
                aim.y > front - body.span.bottom + margin)
                return;
            if (!best || front > best->footprint.y + best->footprint.height)
                best = body;
        });
        return best;
    }

    // Who the ball touches, at which fraction of the way.
    struct Touch
    {
        EntityID id;
        float t = 0.f;
    };

    // The first Pokemon it touches on the way from `from` by `delta`.
    std::optional<Touch> firstBody(const Registry &registry, EntityID thrower, const ZSpan &span, float size,
                                   Vec2f from, Vec2f delta)
    {
        const AABB ball{from.x - size / 2.f, from.y - size / 2.f, size, size};
        std::optional<Touch> best;
        eachBody(registry, thrower, [&](EntityID id, const Volume &body)
        {
            if (!body.span.overlaps(span))
                return;
            const float t = MoveMotionSystem::sweepEntry(ball, delta, body.footprint);
            if (t >= 0.f && (!best || t < best->t))
                best = Touch{id, t};
        });
        return best;
    }

    // How high it is `t` of the way through its arc.
    float arcHeight(const ThrownBallComponent &ball, float t)
    {
        return ball.fromZ + (ball.toZ - ball.fromZ) * t + 4.f * ball.rise * t * (1.f - t);
    }

    // Where a ball that came down at `at` will lie. Asked as the thrower, who is to
    // fetch it: they aren't in its way, and the edge of a battle's field keeps it in.
    // If no place is near enough (the middle of a lake), it is looked for on the way back.
    Vec2f restingPlace(const Registry &registry, const INavigationQuery &navigation, EntityID id,
                       const ThrownBallComponent &ball, Vec2f at, float tileSize)
    {
        const auto *collider = registry.get<CollisionComponent>(id);
        if (!collider)
            return at;
        const float way = distance(at, ball.start);
        for (float back = 0.f;; back += tileSize)
        {
            const Vec2f place = back < way ? along(at, ball.start, back / way) : ball.start;
            if (const std::optional<Vec2f> spot = FreeSpot::nearest(navigation, *collider, place, ball.thrower,
                                                                    Traversal::Walking, kReachTiles * tileSize))
                return *spot;
            if (back >= way)
                return ball.start; // where the thrower stood
        }
    }

    // From here on it falls, by a drop's gravity: that of a drop's first arc.
    void beginFall(const Registry &registry, const INavigationQuery &navigation, EntityID id,
                   ThrownBallComponent &ball, Vec2f at, const DropBounceConfig &bounce, float tileSize)
    {
        const float gravity =
            bounce.airTime > 0.f ? 8.f * bounce.height * tileSize / (bounce.airTime * bounce.airTime) : 0.f;
        ball.phase = BallPhase::Falling;
        ball.from = at;
        ball.to = restingPlace(registry, navigation, id, ball, at, tileSize);
        ball.fromZ = ball.z;
        ball.toZ = 0.f;
        ball.drop = gravity > 0.f ? std::sqrt(2.f * ball.z / gravity) : 0.f;
        ball.seconds = ball.drop + DropBounce::seconds(bounce) - bounce.airTime; // without the jump a drop begins with
        ball.age = 0.f;
        ball.fromRotation = std::fmod(ball.rotation, 360.f);
    }

    // Who it hit, if a Pokemon stopped it.
    std::optional<EntityID> fly(const Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
             const FloatRect &limits, EntityID id, ThrownBallComponent &ball, PositionComponent &pos,
             const DropBounceConfig &bounce, float tileSize, float dt)
    {
        const auto wayAt = [&ball](float age) { return std::min(age / ball.seconds, 1.f); };
        const float size = kSizeTiles * tileSize;
        const float before = wayAt(ball.age);
        ball.age += dt;
        const float after = wayAt(ball.age);
        ball.rotation = ball.spin * ball.age;

        const int steps =
            std::max(1, static_cast<int>(std::ceil(distance(ball.from, ball.to) * (after - before) / kStep)));
        const float share = (after - before) / static_cast<float>(steps);
        for (int i = 0; i < steps; ++i)
        {
            const float t0 = before + share * static_cast<float>(i);
            const float t1 = i + 1 == steps ? after : t0 + share;
            const Vec2f from = along(ball.from, ball.to, t0);
            const Vec2f to = along(ball.from, ball.to, t1);
            const float z0 = arcHeight(ball, t0);
            const float z1 = arcHeight(ball, t1);
            const ZSpan span{std::min(z0, z1), std::max(z0, z1) + size};

            std::optional<Touch> touch = firstBody(registry, ball.thrower, span, size, from, to - from);
            std::optional<float> stop = touch ? std::optional(touch->t) : std::nullopt;
            if (const auto obstacle = MovePath::firstObstacle(registry, navigation, spatial, span, from, to - from);
                obstacle && (!stop || *obstacle < *stop))
            {
                stop = obstacle;
                touch.reset();
            }
            if (!stop && !limits.contains(to))
                stop = 0.f;

            const Vec2f at = stop ? along(from, to, *stop) : to;
            pos = PositionComponent{at.x, at.y};
            ball.z = std::max(0.f, z0 + (z1 - z0) * stop.value_or(1.f));
            if (stop)
            {
                beginFall(registry, navigation, id, ball, at, bounce, tileSize);
                return touch ? std::optional(touch->id) : std::nullopt;
            }
        }
        if (after >= 1.f)
            beginFall(registry, navigation, id, ball, {pos.x, pos.y}, bounce, tileSize);
        return std::nullopt;
    }

    // False once it lies still.
    bool fall(ThrownBallComponent &ball, PositionComponent &pos, const DropBounceConfig &bounce, float tileSize,
              float dt)
    {
        if (ball.hold > 0.f)
        {
            ball.hold -= dt;
            return true;
        }
        ball.age += dt;
        const bool still = ball.age >= ball.seconds;
        const float t = still ? 1.f : ball.age / ball.seconds;
        const Vec2f at = along(ball.from, ball.to, t);
        pos = PositionComponent{at.x, at.y};
        const float down = ball.drop > 0.f ? ball.age / ball.drop : 1.f;
        ball.z = down < 1.f ? ball.fromZ * (1.f - down * down)
                            : DropBounce::heightAt(bounce.airTime + ball.age - ball.drop, bounce) * tileSize;
        // On to the next full turn, the way it was turning.
        const float full = ball.fromRotation > 0.f ? 360.f : ball.fromRotation < 0.f ? -360.f : 0.f;
        ball.rotation = ball.fromRotation + (full - ball.fromRotation) * t;
        return !still;
    }
}

ThrownBallComponent launch(const Registry &registry, EntityID thrower, Vec2f aim, const CaptureConfig &config,
                           float tileSize)
{
    const float half = kSizeTiles * tileSize / 2.f;
    const Volume body = bodyOf(registry, thrower, *registry.get<PositionComponent>(thrower));
    ThrownBallComponent ball;
    ball.thrower = thrower;
    ball.start = ball.from = middleOf(body.footprint);
    ball.fromZ = ball.z = std::max(0.f, middleZ(body) - half);
    ball.to = aim;
    if (const std::optional<Volume> target = aimedAt(registry, thrower, aim, kAimMarginTiles * tileSize))
    {
        ball.to = middleOf(target->footprint);
        ball.toZ = std::max(0.f, middleZ(*target) - half);
    }
    float way = distance(ball.from, ball.to);
    if (const float range = config.range * tileSize; way > range)
    {
        ball.to = along(ball.from, ball.to, range / way);
        ball.toZ = 0.f;
        way = range;
    }
    ball.rise = config.arc * way;
    ball.seconds = std::max(kShortestFlight, way / (config.speed * tileSize));
    ball.spin = (ball.to.x < ball.from.x ? -360.f : 360.f) * config.spin;
    return ball;
}

std::vector<Hit> update(Registry &registry, const INavigationQuery &navigation, const SpatialIndex &spatial,
                        const FloatRect &limits, const DropBounceConfig &bounce, float tileSize, float dt)
{
    std::vector<Hit> hits;
    for (const EntityID id : registry.collect<ThrownBallComponent, PositionComponent>()) // a copy: some lose theirs
    {
        ThrownBallComponent &ball = *registry.get<ThrownBallComponent>(id);
        PositionComponent &pos = *registry.get<PositionComponent>(id);
        if (ball.phase == BallPhase::Flying)
        {
            if (const auto target = fly(registry, navigation, spatial, limits, id, ball, pos, bounce, tileSize, dt))
                hits.push_back({id, *target});
        }
        else if (!fall(ball, pos, bounce, tileSize, dt))
        {
            const bool caught = ball.caught;
            registry.remove<ThrownBallComponent>(id);
            if (caught)
                registry.add<LifetimeComponent>(id).remainingSeconds = kCaughtRest;
        }
    }
    return hits;
}
} // namespace ThrownBallSystem

} // namespace pokemon_rpg
