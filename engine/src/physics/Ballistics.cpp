#include "engine/physics/Ballistics.h"

#include <cmath>

namespace engine::Ballistics
{
Arc arcOf(float height, float airTime)
{
    return Arc{4.f * height / airTime, 8.f * height / (airTime * airTime)};
}

float heightAt(float from, const Arc &arc, float t)
{
    return from + arc.v0 * t - 0.5f * arc.gravity * t * t;
}

float heightOnWay(float height, float way)
{
    return 4.f * height * way * (1.f - way);
}

float fallTime(float height, float gravity)
{
    return gravity > 0.f ? std::sqrt(2.f * height / gravity) : 0.f;
}

} // namespace engine::Ballistics
