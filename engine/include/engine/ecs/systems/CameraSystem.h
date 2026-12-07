#pragma once

#include <SFML/Graphics/Rect.hpp>

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/CameraComponent.h"

namespace CameraSystem {

// Centers the camera on target, clamped so the view stays inside worldBounds
// (world pixels). On an axis where the world is smaller than the view, the
// camera centers on the world instead.
void update(const PositionComponent& target, const sf::FloatRect& worldBounds, CameraComponent& camera);

}
