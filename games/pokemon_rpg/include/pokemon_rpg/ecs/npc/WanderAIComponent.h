// WanderAIComponent.h
#pragma once

namespace pokemon_rpg
{
enum class CreatureState {
    Idle,
    Moving,
    Jumping
};

// The wander AI's state (CreatureAISystem): what it is doing and where it
// heads. It decides the creature's intent; its speed is the creature's
// FreeMovementComponent's (D97). Pure state: all logic lives in CreatureAISystem.
struct WanderAIComponent {
    CreatureState state = CreatureState::Idle;
    float stateTimer = 0.f;
    float targetX = 0.f;
    float targetY = 0.f;
    float movingElapsed = 0.f;

    WanderAIComponent() = default;
};

} // namespace pokemon_rpg
