#pragma once

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct Species; // content/metadata/Species.h; a handle only needs the name

// ---------------------------------------------------------------------------
// Progression events: exp, levels and evolution (ProgressionService, EvolutionService). Published on PokemonGame's EventBus and
// delivered in PokemonGame::onFrameEnd, every frame, whichever state is on
// top (D5). Facts (past tense) report a change that already happened;
// handlers never repeat it (D1). Every event has a producer.
// ---------------------------------------------------------------------------

// ProgressionService::grant: `entity` gained `amount` exp. `position` is where
// it stood, for the popup.
struct ExperienceGained
{
    engine::EntityID entity;
    int amount = 0;
    engine::Vec2f position{0.f, 0.f};
};

// ProgressionService::grant: `entity` reached `level` (one event per level,
// after ExperienceGained), its stats and max HP already raised.
struct LeveledUp
{
    engine::EntityID entity;
    int level = 0;
    engine::Vec2f position{0.f, 0.f};
};

// EvolutionService::commit: `entity` evolved from `from` into `into`; its
// species, stats, max HP and form are already the new ones.
struct Evolved
{
    engine::EntityID entity;
    engine::AssetHandle<Species> from;
    engine::AssetHandle<Species> into;
};

} // namespace pokemon_rpg
