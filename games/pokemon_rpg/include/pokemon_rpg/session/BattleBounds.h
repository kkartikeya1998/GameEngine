#pragma once

#include <algorithm>
#include <optional>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/math/AABB.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"

namespace pokemon_rpg
{
// The edge of a battle's field (docs/14_trainer_battle T03, D142, D149): who
// fights stays wholly inside `area`, everyone else wholly outside. Touching it
// is allowed on both sides. It reaches every height, so nobody jumps or flies
// over it. Written by the battle's stage only, and read by
// SessionNavigation::isBlocked, which every walk, dash and free spot asks.
// Someone on the wrong side can't move until they are across, so the stage
// places who fights, and takes the others away, as it sets this.
struct BattleBounds
{
    std::optional<BattleArea> area; // none: no edge. A fight in the open world has none
    std::vector<engine::EntityID> fighters;

    // Whether the edge keeps `self` from having its box there.
    bool blocks(const engine::AABB &box, engine::EntityID self) const
    {
        if (!area)
            return false;
        const bool fights = std::ranges::find(fighters, self) != fighters.end();
        return fights ? !area->containsBox(box) : area->overlapsBox(box);
    }
};

} // namespace pokemon_rpg
