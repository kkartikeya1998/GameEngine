#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

#include <algorithm>

#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
namespace VerticalMotion
{
    Arc arcOf(float height, float airTime)
    {
        return Arc{4.f * height / airTime, 8.f * height / (airTime * airTime)};
    }

    Jump jumpOf(const JumpConfig &config, float tileSize)
    {
        return Jump{arcOf(config.height * tileSize, config.airTime), config.buffer, config.recovery};
    }

    float verticalSpeed(const Airborne &airborne, const Arc &arc)
    {
        return airborne.v0 - arc.gravity * airborne.t;
    }

    float progress(const Airborne &airborne, const Arc &arc)
    {
        if (!(arc.v0 > 0.f))
            return 0.5f;
        return (arc.v0 - verticalSpeed(airborne, arc)) / (2.f * arc.v0);
    }

    bool takeOff(ElevationComponent &elevation, const Jump &jump, bool pressed)
    {
        if (pressed)
            elevation.jumpBuffer = jump.buffer;
        if (!elevation.grounded() || elevation.recovery > 0.f || elevation.jumpBuffer <= 0.f)
            return false;
        elevation.mode = Airborne{elevation.z, jump.arc.v0, 0.f};
        elevation.jumpBuffer = 0.f;
        return true;
    }

    void step(ElevationComponent &elevation, const Jump &jump, const Floor &floor, float dt)
    {
        elevation.floor = floor;
        if (elevation.grounded())
        {
            elevation.recovery = std::max(0.f, elevation.recovery - dt);
            if (!(elevation.z > floor.z))
            {
                elevation.z = floor.z;
                return;
            }
            elevation.mode = Airborne{elevation.z, 0.f, 0.f}; // walked off a top
        }

        auto *airborne = std::get_if<Airborne>(&elevation.mode);
        if (!airborne)
            return; // Flying: nothing moves it yet

        airborne->t += dt;
        elevation.jumpBuffer = std::max(0.f, elevation.jumpBuffer - dt);
        const float t = airborne->t;
        elevation.z = airborne->z0 + airborne->v0 * t - 0.5f * jump.arc.gravity * t * t;
        if (elevation.z <= floor.z)
        {
            elevation.z = floor.z;
            elevation.mode = Grounded{};
            elevation.recovery = jump.recovery;
        }
    }
}

} // namespace pokemon_rpg
