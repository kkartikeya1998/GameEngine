#pragma once
#include <string>
#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/math/Vec2.h"

namespace engine { class AssetDatabase; }
namespace engine { class PrefabLibrary; }
namespace engine { class Random; }
namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class INavigationQuery;
struct GameConfig;
struct OpponentDefeated;

// ---------------------------------------------------------------------------
// DropService — what beaten opponents leave on the ground (docs/16_battle_state
// BS07, D185, D187).
//
// It subscribes to OpponentDefeated, as ProgressionService does for exp. A wild
// opponent, and the leader of a team, may leave what its species lists
// (Species::drops), each entry rolled on its own; a team's other members
// GameConfig::teamDrops, by their level. Any other opponent leaves nothing, and
// draws nothing from Random; nor does an entry that always drops.
//
// A drop is the prefab of its item (prefabOf) with a DroppedComponent, so that it
// can be picked up while the battle goes on. It lies where the opponent stood,
// or at the nearest spot within kReachTiles where the player could be on foot: in the map,
// on ground one can walk on (a flyer may be beaten over water), in nothing solid,
// and inside the edge of a battle's field. Without such a spot there is no drop.
// It bounces there (DropBounce, D195), can be picked up from its first landing on,
// and stays until it is or the map changes.
//
// The event arrives after the tick, when a map change may have replaced the world
// the opponent was in. Then the event's player is gone too, and nothing is dropped.
//
// Owned by GameSession. The registry (its World's), the index and the navigation are
// the session's, declared before it; the prefabs, AssetDatabase, EventBus, Random and
// GameConfig are PokemonGame's and outlive every session.
// ---------------------------------------------------------------------------
class DropService
{
public:
    // How far from its place a drop may lie, in tiles.
    static constexpr float kReachTiles = 2.f;

    DropService(engine::Registry &registry, engine::SpatialIndex &spatial, const INavigationQuery &navigation,
                const engine::PrefabLibrary &prefabs, const engine::AssetDatabase &assets, engine::EventBus &events,
                engine::Random &random, const GameConfig &config);

    // The subscription captures `this`.
    DropService(const DropService &) = delete;
    DropService &operator=(const DropService &) = delete;

    // The prefab that lies on the ground for `item`: "items/<item>". SessionContent::checkDrops
    // has seen that there is one for everything that can be dropped.
    static std::string prefabOf(const std::string &item) { return "items/" + item; }

private:
    void onDefeated(const OpponentDefeated &defeated);
    bool rolls(float chance);
    void drop(const std::string &item, int quantity, engine::Vec2f at, engine::EntityID player);

    engine::Registry &registry_;
    engine::SpatialIndex &spatial_;
    const INavigationQuery &navigation_;
    const engine::PrefabLibrary &prefabs_;
    const engine::AssetDatabase &assets_;
    engine::Random &random_;
    const GameConfig &config_;
    engine::SubscriptionSet subs_; // last: the handler goes before the members it reaches
};

} // namespace pokemon_rpg
