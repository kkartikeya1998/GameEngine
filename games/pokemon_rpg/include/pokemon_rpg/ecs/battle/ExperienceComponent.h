#pragma once

namespace pokemon_rpg
{
// A creature's total exp (as in the games: not reset at a level up). Added by
// the "creature" component as the start of its level on its species' curve
// (Experience::at); raised only by ProgressionService (E05), and replaced with
// the rest of the Pokemon when another leads (PartyService).
struct ExperienceComponent
{
    int exp = 0;
};

} // namespace pokemon_rpg
