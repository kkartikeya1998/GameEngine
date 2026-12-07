#include "game/world/World.h"

#include "game/core/GameConfig.h"

World::World(const AssetDatabase& assets, const EntityFactory& entities, const GameConfig& config)
    : loader_(assets, entities, config), active_map_(1, 1, config.tileSize)
{
}

void World::loadMap(int mapId, Random& random)
{
    registry_.clear();
    loader_.loadInto(registry_, active_map_, mapId, random);
}
