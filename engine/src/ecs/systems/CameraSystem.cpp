#include "engine/ecs/systems/CameraSystem.h"

#include <algorithm>

namespace engine
{
void CameraSystem::update(const PositionComponent &target, const FloatRect &worldBounds, CameraComponent &camera)
{
    const float left = worldBounds.position.x;
    const float top = worldBounds.position.y;
    const float worldW = worldBounds.size.x;
    const float worldH = worldBounds.size.y;

    float halfW = camera.viewWidth / 2.f;
    float halfH = camera.viewHeight / 2.f;

    // If the world is smaller than the viewport in a given axis, center
    // on the world itself instead of the target, so we never try to
    // clamp into an inverted (min > max) range.
    camera.centerX = (worldW <= camera.viewWidth)
                         ? left + worldW / 2.f
                         : std::clamp(target.x, left + halfW, left + worldW - halfW);

    camera.centerY = (worldH <= camera.viewHeight)
                         ? top + worldH / 2.f
                         : std::clamp(target.y, top + halfH, top + worldH - halfH);
}

} // namespace engine
