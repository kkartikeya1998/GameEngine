#pragma once

namespace pokemon_rpg
{
// On a world item (WorldItemComponent) that a beaten Pokemon left, or that was
// thrown (CaptureService): the only kind that can be picked up while a battle runs
// (docs/16_battle_state, D185; D227).
// Runtime only: no file names it.
struct DroppedComponent
{
};

} // namespace pokemon_rpg
