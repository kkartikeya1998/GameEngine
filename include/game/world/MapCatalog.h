#pragma once

#include <filesystem>
#include <vector>

#include "game/core/ContentManifest.h"

// ---------------------------------------------------------------------------
// MapCatalog — which file holds which map id, as the content manifest lists
// them (ContentManifest::maps). Nothing is scanned. The manifest loader
// rejects duplicate ids; if a list built in code repeats one anyway, the
// first entry wins (WARN).
// ---------------------------------------------------------------------------
class MapCatalog
{
public:
    explicit MapCatalog(const std::vector<MapRef> &maps);

    // The file for `id`, or nullptr if the list has no such map.
    const std::filesystem::path *find(int id) const;
    std::size_t size() const { return maps_.size(); }

private:
    std::vector<MapRef> maps_;
};
