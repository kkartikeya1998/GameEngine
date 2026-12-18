#pragma once

#include <vector>

#include "pokemon_rpg/domain/battle/IBattleStage.h"

namespace pokemon_rpg
{
// The session's IBattleStage: the only code that hides, brings back or places
// anyone for a battle (trainer_battle, D147). It does nothing until T06: no
// battle has a venue yet, so the director never calls it. Owned by GameSession.
class BattleStage final : public IBattleStage
{
public:
    std::vector<engine::EntityID> makeParty(engine::EntityID) override { return {}; }
    void enter(const BattleSetup &) override {}
    void bringIn(engine::EntityID, engine::Vec2f) override {}
    void leave() override {}
    void forget() override {}
};

} // namespace pokemon_rpg
