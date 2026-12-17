#include "pokemon_rpg/ecs/movement/VerticalMotion.h"

#include <algorithm>
#include <cmath>
#include <numbers>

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
        if (elevation.hovering())
            elevation.mode = Airborne{elevation.z, 0.f, 0.f}; // no longer held up: it falls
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

        auto &airborne = std::get<Airborne>(elevation.mode); // the only mode left
        airborne.t += dt;
        elevation.jumpBuffer = std::max(0.f, elevation.jumpBuffer - dt);
        const float t = airborne.t;
        elevation.z = airborne.z0 + airborne.v0 * t - 0.5f * jump.arc.gravity * t * t;
        if (elevation.z <= floor.z)
        {
            elevation.z = floor.z;
            elevation.mode = Grounded{};
            elevation.recovery = jump.recovery;
        }
    }

    Hover hoverOf(const FlightConfig &config, float tileSize)
    {
        return Hover{config.height * tileSize, config.battleHeight * tileSize, config.ease, config.bob * tileSize,
                     config.bobPeriod};
    }

    bool hover(ElevationComponent &elevation, const Hover &hover, float aboveFloor, const Floor &floor, float dt)
    {
        elevation.floor = floor;
        if (!elevation.hovering())
        {
            elevation.mode = Hovering{elevation.z, 0.f}; // takes over from the ground or an arc
            elevation.jumpBuffer = 0.f;
            elevation.recovery = 0.f;
        }
        auto &hovering = std::get<Hovering>(elevation.mode);
        hovering.t = std::fmod(hovering.t + dt, hover.bobPeriod);
        const float goal = floor.z + aboveFloor;
        hovering.base += (goal - hovering.base) * (1.f - std::exp(-hover.ease * dt));
        hovering.base = std::max(hovering.base, floor.z);
        if (aboveFloor <= 0.f) // a landing: straight down, no bob
        {
            elevation.z = hovering.base;
            if (elevation.z - floor.z >= kTouchDown)
                return false;
            elevation.z = floor.z;
            elevation.mode = Grounded{};
            return true;
        }
        const float bob = hover.bob * std::sin(2.f * std::numbers::pi_v<float> * hovering.t / hover.bobPeriod);
        elevation.z = std::max(floor.z, hovering.base + bob);
        return false;
    }
}

} // namespace pokemon_rpg
