#include "pokemon_rpg/content/metadata/MoveMotions.h"

#include <format>

namespace pokemon_rpg
{
using engine::JsonReader;

MotionRegistry MotionRegistry::withBuiltinMotions()
{
    MotionRegistry motions;
    motions.add<DashMotion>(
        "dash",
        [](JsonReader &in)
        {
            DashMotion m;
            m.range = in.required<float>("range");
            m.speed = in.required<float>("speed");
            if (in.contains("reach"))
                m.reach = in.required<float>("reach");
            m.windup = in.optional<float>("windup", 0.f);
            return m;
        },
        [](const DashMotion &m, MotionCheck &check)
        {
            check.expect(m.range > 0.f, "range", std::format("must be > 0 (got {})", m.range));
            check.expect(m.speed > 0.f, "speed", std::format("must be > 0 (got {})", m.speed));
            if (m.reach)
                check.expect(*m.reach > 0.f, "reach", std::format("must be > 0 (got {})", *m.reach));
            check.expect(m.windup >= 0.f, "windup", std::format("must be >= 0 (got {})", m.windup));
        });
    motions.add<WaveMotion>(
        "wave",
        [](JsonReader &in)
        {
            WaveMotion m;
            m.range = in.required<float>("range");
            m.speed = in.required<float>("speed");
            m.width = in.required<float>("width");
            m.depth = in.required<float>("depth");
            m.height = in.required<float>("height");
            m.windup = in.optional<float>("windup", 0.f);
            return m;
        },
        [](const WaveMotion &m, MotionCheck &check)
        {
            check.expect(m.range > 0.f, "range", std::format("must be > 0 (got {})", m.range));
            check.expect(m.speed > 0.f, "speed", std::format("must be > 0 (got {})", m.speed));
            check.expect(m.width > 0.f, "width", std::format("must be > 0 (got {})", m.width));
            check.expect(m.depth > 0.f, "depth", std::format("must be > 0 (got {})", m.depth));
            check.expect(m.height > 0.f, "height", std::format("must be > 0 (got {})", m.height));
            check.expect(m.windup >= 0.f, "windup", std::format("must be >= 0 (got {})", m.windup));
        });
    motions.add<ProjectileMotion>(
        "projectile",
        [](JsonReader &in)
        {
            ProjectileMotion m;
            m.range = in.required<float>("range");
            m.speed = in.required<float>("speed");
            m.size = in.required<float>("size");
            m.height = in.required<float>("height");
            m.windup = in.optional<float>("windup", 0.f);
            return m;
        },
        [](const ProjectileMotion &m, MotionCheck &check)
        {
            check.expect(m.range > 0.f, "range", std::format("must be > 0 (got {})", m.range));
            check.expect(m.speed > 0.f, "speed", std::format("must be > 0 (got {})", m.speed));
            check.expect(m.size > 0.f, "size", std::format("must be > 0 (got {})", m.size));
            check.expect(m.height > 0.f, "height", std::format("must be > 0 (got {})", m.height));
            check.expect(m.windup >= 0.f, "windup", std::format("must be >= 0 (got {})", m.windup));
        });
    motions.add<BurstMotion>(
        "burst",
        [](JsonReader &in)
        {
            BurstMotion m;
            m.radius = in.required<float>("radius");
            m.radiusY = in.required<float>("radiusY");
            m.height = in.required<float>("height");
            if (in.contains("range"))
                m.range = in.required<float>("range");
            m.groundOnly = in.optional<bool>("groundOnly", false);
            m.delay = in.optional<float>("delay", 0.f);
            m.grow = in.optional<float>("grow", 0.f);
            m.windup = in.optional<float>("windup", 0.f);
            return m;
        },
        [](const BurstMotion &m, MotionCheck &check)
        {
            check.expect(m.radius > 0.f, "radius", std::format("must be > 0 (got {})", m.radius));
            check.expect(m.radiusY > 0.f, "radiusY", std::format("must be > 0 (got {})", m.radiusY));
            check.expect(m.height > 0.f, "height", std::format("must be > 0 (got {})", m.height));
            if (m.range)
                check.expect(*m.range > 0.f, "range", std::format("must be > 0 (got {})", *m.range));
            check.expect(m.delay >= 0.f, "delay", std::format("must be >= 0 (got {})", m.delay));
            check.expect(m.grow >= 0.f, "grow", std::format("must be >= 0 (got {})", m.grow));
            check.expect(m.windup >= 0.f, "windup", std::format("must be >= 0 (got {})", m.windup));
        });
    motions.add<ConeMotion>(
        "cone",
        [](JsonReader &in)
        {
            ConeMotion m;
            m.range = in.required<float>("range");
            m.width = in.required<float>("width");
            m.speed = in.required<float>("speed");
            m.duration = in.required<float>("duration");
            m.height = in.required<float>("height");
            m.windup = in.optional<float>("windup", 0.f);
            return m;
        },
        [](const ConeMotion &m, MotionCheck &check)
        {
            check.expect(m.range > 0.f, "range", std::format("must be > 0 (got {})", m.range));
            check.expect(m.width > 0.f, "width", std::format("must be > 0 (got {})", m.width));
            check.expect(m.speed > 0.f, "speed", std::format("must be > 0 (got {})", m.speed));
            check.expect(m.duration > 0.f, "duration", std::format("must be > 0 (got {})", m.duration));
            check.expect(m.height > 0.f, "height", std::format("must be > 0 (got {})", m.height));
            check.expect(m.windup >= 0.f, "windup", std::format("must be >= 0 (got {})", m.windup));
        });
    return motions;
}

} // namespace pokemon_rpg
