#pragma once

namespace engine
{

enum class Direction {
    UP,
    UP_RIGHT,
    RIGHT,
    DOWN_RIGHT,
    DOWN,
    DOWN_LEFT,
    LEFT,
    UP_LEFT,
    NONE
};

struct DirectionComponent {
    Direction facing = Direction::NONE;

    DirectionComponent() = default;
    explicit DirectionComponent(Direction facing) : facing(facing) {}
};

} // namespace engine
