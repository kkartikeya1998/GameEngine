#include "game/world/World.h"

World::World(const AssetDatabase& assets, const EntityFactory& entities)
    : loader_(assets, entities)
{
}

void World::loadMap(int mapId)
{
    registry_.clear();
    loader_.loadInto(registry_, active_map_, mapId);
}