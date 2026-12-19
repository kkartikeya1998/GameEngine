#pragma once

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct CameraShakeConfig;

// ---------------------------------------------------------------------------
// CameraShake — the picture shakes when the player is hit (D191): a quick sine
// that dies away evenly, without random numbers. It only says how far the picture
// is off; GameplayRenderer draws it so. The session's camera stays still, and so
// does the aim, which goes through that.
// ---------------------------------------------------------------------------
class CameraShake
{
public:
    // `config` is GameConfig's, PokemonGame's, which outlives every state.
    explicit CameraShake(const CameraShakeConfig &config) : config_(config) {}

    // A hit that took `share` (0 to 1) of the player's health starts it again, as
    // strong as that or as the shake still running, whichever is more. None for 0.
    void hit(float share);
    void update(float dt);

    // How far it goes at most now, in world px; 0 when it is over.
    float strength() const;
    // How far the picture is off now: whole world px, so no seams show between tiles.
    engine::Vec2f offset() const;

private:
    const CameraShakeConfig &config_;
    float start_ = 0.f; // its strength at the hit
    float age_ = 0.f;   // s since the hit
};

} // namespace pokemon_rpg
