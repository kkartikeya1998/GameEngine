#pragma once

#include <memory>
#include <string>

#include "game/world/World.h"
#include "engine/ecs/Registry.h"
#include "engine/math/AABB.h"
#include "game/ecs/factories/PlayerFactory.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "engine/events/EventQueue.h"
#include "game/events/GameEvents.h"
#include "game/domain/inventory/InventoryService.h"
#include "game/ecs/inventory/ItemGrant.h"

struct GameConfig;
class Random;

// ---------------------------------------------------------------------------
// GameController — manages World and Player lifecycle.
// ---------------------------------------------------------------------------

class GameController
{
public:
    GameController(int startMapId, int playerX, int playerY, const AssetDatabase &assets, EventQueue<GameEvent> &events,
                   const GameConfig &config, Random &random);

    World *getWorld() { return &world_; }
    EntityID getPlayer() { return playerId_; }
    const Map &getActiveMap() { return world_.getActiveMap(); }
    InventoryService &inventory() { return inventory_; }
    // InventoryService::grant as an ItemGrantFn for ecs code (D14). Bound to
    // this controller: don't call it after the controller is destroyed.
    ItemGrantFn itemGrant();

    void update(float dt, const PlayerControlComponent &input);
    void changeMap(int mapId, float newX, float newY);

private:
    const AssetDatabase &assets_;
    EventQueue<GameEvent> &events_;
    const GameConfig &config_; // PokemonGame's, like events_: outlives every state and so this controller
    Random &random_;           // PokemonGame's, same lifetime as config_
    EntityFactory entityFactory_; // before world_: World/MapLoader hold a reference to it
    World world_;
    InventoryService inventory_; // after world_: holds a reference to world_'s Registry
    EntityID playerId_;
    bool isPositionBlockedFor(EntityID id, const AABB &box);
    void checkItemPickups();

};