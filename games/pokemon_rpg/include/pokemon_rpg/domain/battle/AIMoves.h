#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "pokemon_rpg/ecs/battle/BattleAIComponent.h"

namespace engine { class AssetDatabase; }

namespace pokemon_rpg
{
struct MoveMotion;
struct MovesetComponent;

// ---------------------------------------------------------------------------
// AIMoves — what an opponent's AI needs to know about its moves (D168), from their
// motions, in world px. A new motion says here how it reaches its target. Pure.
// ---------------------------------------------------------------------------
namespace AIMoves
{
    // None for a motion this doesn't know: an opponent then never uses the move.
    std::optional<AIMove> of(const MoveMotion &motion, std::size_t slot, float tileSize);

    // The moveset's moves an opponent can use, in slot order.
    std::vector<AIMove> of(const MovesetComponent &moveset, const engine::AssetDatabase &assets, float tileSize);
}

} // namespace pokemon_rpg
