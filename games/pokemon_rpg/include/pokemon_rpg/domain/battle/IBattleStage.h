#pragma once

#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct BattleSetup;

// ---------------------------------------------------------------------------
// IBattleStage: the port through which BattleDirector has the world make room
// for a battle with a venue, and put back afterwards (trainer_battle T01,
// D147). Declared in domain/, implemented in session/ (BattleStage), so the
// director knows nothing of maps, prefabs or bystanders, and a venue on a map of
// its own changes only the stage. The stage knows nothing of hits or turns.
//
// For a battle with a venue the director calls enter once, bringIn for each
// opponent sent out later, takeOut for each one beaten, then leave once, before
// BattleEnded; or forget in place of leave, at any point, if the map changed. A
// battle without a venue never calls it. No call may call the director back.
// ---------------------------------------------------------------------------
class IBattleStage
{
public:
    virtual ~IBattleStage() = default;

    // The team of `leader` in the order they are sent out, itself first (D156,
    // D157). The others are made here, away: BattleDirector::start wants opponents
    // that exist and have HP. They go with leave, also if start refuses them; with
    // forget they are gone already.
    virtual std::vector<engine::EntityID> makeParty(engine::EntityID leader) = 0;

    // The world makes room: bystanders go, the player and the first
    // `setup.atOnce` opponents take their places. Called while the screen is
    // black; someone in `setup` may have stopped existing since the start.
    virtual void enter(const BattleSetup &setup) = 0;

    // `opponent` is sent out: it appears at `place`, or the nearest free spot.
    virtual void bringIn(engine::EntityID opponent, engine::Vec2f place) = 0;

    // `opponent` is beaten: it leaves the field at once, not only when the next one
    // comes. Its part in the battle is over; a wild one is destroyed right after.
    virtual void takeOut(engine::EntityID opponent) = 0;

    // Everything is as it was before enter and makeParty, but for a leader, which has
    // full HP. Also called for a start that was refused, so without an enter, even
    // after a battle's own leave.
    virtual void leave() = 0;

    // The map changed, so every entity is gone: nothing to restore.
    virtual void forget() = 0;
};

} // namespace pokemon_rpg
