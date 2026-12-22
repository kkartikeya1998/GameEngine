#pragma once

namespace engine
{
// ---------------------------------------------------------------------------
// Ballistics — how high something is that was thrown up or falls, from the time
// alone. Nothing here moves anything or knows what it lands on. Any unit of
// length does (the RPG uses world px and tiles); times are in seconds.
// ---------------------------------------------------------------------------
namespace Ballistics
{
    // A jump's launch speed (up) and gravity (down).
    struct Arc
    {
        float v0 = 0.f;
        float gravity = 0.f;
    };

    // The arc that rises `height` and comes back down after `airTime` s:
    // v0 = 4h/T, g = 8h/T². Both must be > 0.
    Arc arcOf(float height, float airTime);

    // How high it is t s after it left the height `from`: from + v0·t − g·t²/2.
    // With v0 = 0 it falls.
    float heightAt(float from, const Arc &arc, float t);

    // The same curve by the share of the way, 0 to 1, for an arc that ends as high
    // as it began: 4·height·way·(1 − way), so `height` in the middle and 0 at both ends.
    float heightOnWay(float height, float way);

    // How long a fall from `height` takes, from rest: √(2h/g). 0 without gravity.
    float fallTime(float height, float gravity);
}

} // namespace engine
