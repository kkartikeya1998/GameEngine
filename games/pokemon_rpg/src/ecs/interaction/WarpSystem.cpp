#include "pokemon_rpg/ecs/interaction/WarpSystem.h"
#include <format>
#include <string>
#include "engine/logging/Logger.h"
#include "pokemon_rpg/ecs/interaction/WarpComponent.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::NullEntity;
using engine::Registry;

void WarpSystem::update(Registry &registry, EntityID player, bool scriptRunning, const MapChangeFn &changeMap)
{
    const EntityID entered = TriggerContacts::update<WarpComponent>(
        registry, player, [](WarpComponent &warp) { return &warp.contact; });
    if (entered == NullEntity)
        return;

    // Copied: changeMap may run code that changes the registry.
    const WarpComponent warp = *registry.get<WarpComponent>(entered);
    if (scriptRunning)
    {
        LOG_DEBUG(std::format("WarpSystem: warp to {}/{} ignored, a script is running", warp.sceneId, warp.spawn));
        return;
    }
    LOG_DEBUG(std::format("WarpSystem: warp to {}/{}", warp.sceneId, warp.spawn));
    changeMap(warp.sceneId, warp.spawn);
}

} // namespace pokemon_rpg
