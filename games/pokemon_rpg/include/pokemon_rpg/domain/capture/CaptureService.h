#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace engine { class EventBus; }
namespace engine { class PrefabLibrary; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class BattleDirector;
class InventoryService;
class PartyService;
struct GameConfig;

// ---------------------------------------------------------------------------
// CaptureService — throwing a ball and catching who it hits (wild_pokemon WP08-WP10,
// D213-D215, D227-D229). A throw
// takes one GameConfig::capture.item from the inventory and makes it a world item
// (DropService::prefabOf) in flight (ThrownBallComponent); ThrownBallSystem moves it.
// Where it lies in the end it is an item like any other, and one that can be picked
// up in a battle too (DroppedComponent), unless it caught somebody: then it is used up.
//
// Owned by GameSession. The registry (its World's), the inventory, the party and the battles are
// the session's, declared before it; the prefabs, EventBus and GameConfig are
// PokemonGame's and outlive every session.
// ---------------------------------------------------------------------------
class CaptureService
{
public:
    CaptureService(engine::Registry &registry, InventoryService &inventory, PartyService &party,
                   BattleDirector &battles, const engine::PrefabLibrary &prefabs, engine::EventBus &events, const GameConfig &config);

    // `thrower` throws a ball at `aim` (world px, a point of the picture) and turns to
    // it. False, and nothing changes, if there is no throw: without a ball or with a
    // full team, which ThrowRefused tells; and while the thrower uses a move or is
    // hurt, or another ball doesn't lie still yet. In a jump one can throw.
    [[nodiscard]] bool throwBall(engine::EntityID thrower, engine::Vec2f aim);

    // `ball`, a thrown one, hit `target` in this step (ThrownBallSystem::Hit). A wild
    // Pokemon that leads no team joins the thrower's team as it is, with its HP and moves,
    // and is out of the world at once, and out of the battle if it is in one, fighting or in
    // reserve (BattleDirector::canWithdraw, withdraw): `target` is destroyed, and
    // the rest is a picture (CatchEffect), for which the ball waits in the air. Publishes
    // PokemonCaught. False, and nothing changes, for anybody else and with a full team.
    [[nodiscard]] bool tryCatch(engine::EntityID ball, engine::EntityID target);

private:
    engine::Registry &registry_;
    InventoryService &inventory_;
    PartyService &party_;
    BattleDirector &battles_;
    const engine::PrefabLibrary &prefabs_;
    engine::EventBus &events_;
    const GameConfig &config_;
};

} // namespace pokemon_rpg
