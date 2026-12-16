#pragma once

#include <cstddef>

#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct PlayerControlComponent
{
    engine::Vec2f move{0.f, 0.f};

    bool sprinting = false;
    bool jumpRequested = false;
    bool interactRequested = false;

    // Keys 1–4 (B10, D55): use the move in `attackSlot` (0–3), aimed at `aim`
    // (world px, the mouse). A press, like interact: kept until a fixed step
    // has run. In the session's intent `aim` is the aim of the pending press.
    bool attackRequested = false;
    std::size_t attackSlot = 0;
    engine::Vec2f aim{0.f, 0.f};
};

} // namespace pokemon_rpg
