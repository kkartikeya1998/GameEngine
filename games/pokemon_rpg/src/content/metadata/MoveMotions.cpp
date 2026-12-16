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
            return m;
        },
        [](const DashMotion &m, MotionCheck &check)
        {
            check.expect(m.range > 0.f, "range", std::format("must be > 0 (got {})", m.range));
            check.expect(m.speed > 0.f, "speed", std::format("must be > 0 (got {})", m.speed));
        });
    return motions;
}

} // namespace pokemon_rpg
