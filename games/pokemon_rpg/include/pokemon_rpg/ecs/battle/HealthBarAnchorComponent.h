#pragma once

namespace pokemon_rpg
{
// Where an entity's health bar sits (the "healthBar" component, B07):
// `offset` image px above its position, usually the top of the creature's
// head. HealthBarRenderer multiplies it by the sprite's render scale. Without
// it, the bar sits above the top of the current animation frame.
struct HealthBarAnchorComponent
{
    float offset = 0.f;
};

} // namespace pokemon_rpg
