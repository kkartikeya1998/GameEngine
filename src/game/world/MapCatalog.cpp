#include "game/world/MapCatalog.h"

#include <algorithm>
#include <format>

#include "engine/logging/Logger.h"

MapCatalog::MapCatalog(const std::vector<MapRef> &maps)
{
    for (const MapRef &map : maps)
    {
        if (const std::filesystem::path *existing = find(map.id))
        {
            LOG_WARNING(std::format("MapCatalog: map id {} for {} is already used by {} — ignored", map.id,
                                    map.path.generic_string(), existing->generic_string()));
            continue;
        }
        maps_.push_back(map);
    }
}

const std::filesystem::path *MapCatalog::find(int id) const
{
    auto it = std::find_if(maps_.begin(), maps_.end(), [id](const MapRef &m) { return m.id == id; });
    return it == maps_.end() ? nullptr : &it->path;
}
