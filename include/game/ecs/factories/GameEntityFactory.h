#pragma once

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/EntityFactory.h"

// ---------------------------------------------------------------------------
// The game's EntityFactory: the engine's core archetype wiring plus field
// builders for the RPG archetype fields:
//   "interaction"  -> InteractableComponent (id must exist in Interaction)
//   "pmdAnimation" -> AnimationComponent whose clip set is that PMD set
//                     (clips resolved by PmdClipResolver)
// Field names come from content/ArchetypeFields.h, where GameAssets registers
// their load-time checks.
// `assets` must outlive the returned factory.
// ---------------------------------------------------------------------------
EntityFactory makeGameEntityFactory(const AssetDatabase &assets);
