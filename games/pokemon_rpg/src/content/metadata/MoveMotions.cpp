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
            m.size = in.required<float>("size");
            m.height = in.required<float>("height");
            m.windup = in.optional<float>("windup", 0.f);
            return m;
        },
        [](const WaveMotion &m, MotionCheck &check)
        {
            check.expect(m.range > 0.f, "range", std::format("must be > 0 (got {})", m.range));
            check.expect(m.speed > 0.f, "speed", std::format("must be > 0 (got {})", m.speed));
            check.expect(m.size > 0.f, "size", std::format("must be > 0 (got {})", m.size));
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
    return motions;
}

} // namespace pokemon_rpg
