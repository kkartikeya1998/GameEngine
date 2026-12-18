#pragma once

#include "engine/math/Vec2.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"

namespace pokemon_rpg
{
// Where a battle takes place when not simply where it began (trainer_battle
// T01, D147). Data only: the stage (IBattleStage) puts both sides there.
// A separate battlefield would add the map it is on.
struct BattleVenue
{
    BattleArea area;             // it never moves (D141)
    engine::Vec2f playerPlace;   // where each side starts, world px
    engine::Vec2f opponentPlace; // also where the next opponent is sent out
};

} // namespace pokemon_rpg
