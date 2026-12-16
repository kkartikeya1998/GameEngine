#pragma once
#include <string>

namespace pokemon_rpg
{
enum class MovementState {
    Idle,
    Walking,
    Sprinting,
    Jumping
};

struct MovementStateComponent {
    MovementState current = MovementState::Idle;
};

inline std::string toString(MovementState state) {
    switch (state) {
        case MovementState::Idle:      return "idle";
        case MovementState::Walking:   return "walk";
        case MovementState::Sprinting: return "run";
        case MovementState::Jumping:   return "jump";
    }
    return "walk";
}

} // namespace pokemon_rpg
