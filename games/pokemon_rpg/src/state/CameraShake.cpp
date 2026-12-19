#include "pokemon_rpg/state/CameraShake.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
using engine::Vec2f;

namespace
{
    constexpr float kSwings = 12.f; // a second, to the side
    // Up and down it swings at another pace, so it isn't a line. The parts of the
    // strength: together never more than all of it.
    constexpr float kVerticalPace = 1.5f;
    constexpr float kHorizontalPart = 0.8f;
    constexpr float kVerticalPart = 0.6f;
}

void CameraShake::hit(float share)
{
    if (share <= 0.f)
        return;
    const float full = std::min(1.f, share / config_.fullAt);
    const float fresh = std::lerp(config_.strength.min, config_.strength.max, full);
    start_ = std::max(fresh, strength());
    age_ = 0.f;
}

void CameraShake::update(float dt)
{
    if (age_ < config_.duration)
        age_ += dt;
}

float CameraShake::strength() const
{
    return age_ < config_.duration ? start_ * (1.f - age_ / config_.duration) : 0.f;
}

Vec2f CameraShake::offset() const
{
    const float now = strength();
    const float angle = 2.f * std::numbers::pi_v<float> * kSwings * age_;
    return {std::round(now * kHorizontalPart * std::sin(angle)),
            std::round(now * kVerticalPart * std::sin(kVerticalPace * angle))};
}

} // namespace pokemon_rpg
