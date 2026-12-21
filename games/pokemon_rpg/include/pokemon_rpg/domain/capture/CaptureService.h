#pragma once
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace engine { class EventBus; }
namespace engine { class PrefabLibrary; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class InventoryService;
class PartyService;
struct GameConfig;

// ---------------------------------------------------------------------------
// CaptureService — throwing a ball (wild_pokemon WP08, D213-D215, D227). A throw
// takes one GameConfig::capture.item from the inventory and makes it a world item
// (DropService::prefabOf) in flight (ThrownBallComponent); ThrownBallSystem moves it.
// Where it lies in the end it is an item like any other, and one that can be picked
// up in a battle too (DroppedComponent).
//
// Owned by GameSession. The registry (its World's), the inventory and the party are
// the session's, declared before it; the prefabs, EventBus and GameConfig are
// PokemonGame's and outlive every session.
// ---------------------------------------------------------------------------
class CaptureService
{
public:
    CaptureService(engine::Registry &registry, InventoryService &inventory, const PartyService &party,
                   const engine::PrefabLibrary &prefabs, engine::EventBus &events, const GameConfig &config);

    // `thrower` throws a ball at `aim` (world px, a point of the picture) and turns to
    // it. False, and nothing changes, if there is no throw: without a ball or with a
    // full team, which ThrowRefused tells; and while the thrower uses a move or is
    // hurt, or another ball doesn't lie still yet. In a jump one can throw.
    [[nodiscard]] bool throwBall(engine::EntityID thrower, engine::Vec2f aim);

private:
    engine::Registry &registry_;
    InventoryService &inventory_;
    const PartyService &party_;
    const engine::PrefabLibrary &prefabs_;
    engine::EventBus &events_;
    const GameConfig &config_;
};

} // namespace pokemon_rpg
