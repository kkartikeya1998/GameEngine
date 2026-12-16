#pragma once
#include <string>
#include <utility>
#include "pokemon_rpg/ecs/interaction/TriggerContact.h"

namespace pokemon_rpg
{
// A box that takes the player to a spawn of another scene when they walk into
// it (WarpSystem). Needs a collider that isn't solid.
struct WarpComponent
{
    std::string sceneId;
    std::string spawn;
    TriggerContact contact; // runtime: the enter rule
    WarpComponent() = default;
    WarpComponent(std::string sceneId, std::string spawn) : sceneId(std::move(sceneId)), spawn(std::move(spawn)) {}
};

} // namespace pokemon_rpg
