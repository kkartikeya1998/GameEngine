#pragma once

namespace pokemon_rpg
{
// A creature's total exp (as in the games: not reset at a level up). Added by
// the "creature" component as the start of its level on its species' curve
// (Experience::at); changed only by ProgressionService (E05).
struct ExperienceComponent
{
    int exp = 0;
};

} // namespace pokemon_rpg
