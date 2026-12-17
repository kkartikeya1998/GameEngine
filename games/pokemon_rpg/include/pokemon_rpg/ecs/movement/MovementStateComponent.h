#pragma once
#include <string>

namespace pokemon_rpg
{
// How a creature moves along the ground. Where it is vertically (a jump, a
// fall) is ElevationComponent's, which varies independently (docs/10_height).
enum class MovementState {
    Idle,
    Walking,
    Sprinting
};

struct MovementStateComponent {
    MovementState current = MovementState::Idle;
};

inline std::string toString(MovementState state) {
    switch (state) {
        case MovementState::Idle:      return "idle";
        case MovementState::Walking:   return "walk";
        case MovementState::Sprinting: return "run";
    }
    return "walk";
}

} // namespace pokemon_rpg
