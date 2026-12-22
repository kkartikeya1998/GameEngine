#pragma once
#include <optional>

#include "engine/math/Vec2.h"
#include "engine/physics/Volume.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class INavigationQuery;

// ---------------------------------------------------------------------------
// MovePath — what stands in the way of a move that isn't a body: walls, the map's
// edge, and solid things that aren't movers (props) whose span overlaps the given
// one. Water, Pokemon and what isn't solid don't. Pure.
// ---------------------------------------------------------------------------
namespace MovePath
{
    // The fraction of `delta` a point comes from `from` before something stops it;
    // none if nothing does. A wall is looked up at the end of the way only, so keep
    // `delta` short.
    std::optional<float> firstObstacle(const engine::Registry &registry, const INavigationQuery &navigation,
                                       const engine::SpatialIndex &spatial, const engine::ZSpan &span,
                                       engine::Vec2f from, engine::Vec2f delta);

    // How far a point comes on the way to `to`, however long that is: `to` itself if
    // nothing stops it.
    engine::Vec2f reach(const engine::Registry &registry, const INavigationQuery &navigation,
                        const engine::SpatialIndex &spatial, const engine::ZSpan &span, engine::Vec2f from,
                        engine::Vec2f to);

    // Whether nothing is between them.
    bool isClear(const engine::Registry &registry, const INavigationQuery &navigation,
                 const engine::SpatialIndex &spatial, const engine::ZSpan &span, engine::Vec2f from, engine::Vec2f to);
}

} // namespace pokemon_rpg
