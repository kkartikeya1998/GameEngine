#include "pokemon_rpg/ecs/movement/StepRules.h"

#include "pokemon_rpg/world/INavigationQuery.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::EntityID;
using engine::Volume;

namespace
{
    bool mapAllows(const INavigationQuery &navigation, const AABB &footprint, Traversal modes)
    {
        return navigation.inBounds(footprint) && navigation.isPassable(footprint, modes);
    }
}

bool StepRules::isFree(const INavigationQuery &navigation, const Volume &from, const Volume &to, EntityID self,
                       Traversal modes)
{
    return mapAllows(navigation, to.footprint, modes) && !navigation.isStepBlocked(from, to, self);
}

bool StepRules::isFree(const INavigationQuery &navigation, const Volume &at, EntityID self, Traversal modes)
{
    return mapAllows(navigation, at.footprint, modes) && !navigation.isBlocked(at, self);
}

} // namespace pokemon_rpg
