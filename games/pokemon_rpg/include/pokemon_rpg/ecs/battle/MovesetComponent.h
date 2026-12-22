#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include "engine/assets/AssetHandle.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"

namespace pokemon_rpg
{
// The moves a creature knows, by slot (left click, right click, E and Q use slots 0–3, D233). Added
// by the "creature" component from its "moves", or its species' moves. The
// first `count` slots hold a move; the rest are invalid handles.
struct MovesetComponent
{
    std::array<engine::AssetHandle<MoveMetadata>, kMaxMoves> slots{};
    std::size_t count = 0;
    // How often an opponent goes for each slot's move (D175); without its own, game.json's
    // battle.slotWeights. The player's are of no use.
    std::optional<std::array<int, kMaxMoves>> weights;
    // The slot of the last move that started (BattleDirector::useMove); the first until one has.
    std::size_t lastUsed = 0;
};

} // namespace pokemon_rpg
