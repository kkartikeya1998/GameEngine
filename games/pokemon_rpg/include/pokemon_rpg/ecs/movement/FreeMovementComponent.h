#pragma once

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// FreeMovementComponent — pure data for "how this entity moves":
// speed and its sprint scale
// ---------------------------------------------------------------------------
struct FreeMovementComponent {
    float speed = 0.f;
    float sprintMultiplier = 1.5f;

    FreeMovementComponent() = default;
    FreeMovementComponent(float speed, float sprintMultiplier = 1.5f)
        : speed(speed), sprintMultiplier(sprintMultiplier)
    {}
};

} // namespace pokemon_rpg
