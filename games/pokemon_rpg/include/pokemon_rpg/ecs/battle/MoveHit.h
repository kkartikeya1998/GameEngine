#pragma once
#include <optional>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/events/BattleEvents.h"

namespace pokemon_rpg
{
// One move reaching its target (D51): appended by a motion system (B09) to
// the session's hit buffer, drained by BattleDirector::resolveHits in the
// same fixed step. An intermediate result, not a fact: it is not an event.
struct MoveHit
{
    engine::EntityID attacker;
    engine::EntityID target;
    engine::AssetHandle<MoveMetadata> move;
    std::optional<NoEffectReason> noEffect{}; // why it does nothing to the target (D193); none: a hit
};

} // namespace pokemon_rpg
