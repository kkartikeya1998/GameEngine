#pragma once

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/EntityFactory.h"

// ---------------------------------------------------------------------------
// The game's EntityFactory: the engine's core archetype wiring plus field
// builders for the RPG archetype fields:
//   "interaction"  -> InteractableComponent (id must exist in Interaction)
//   "pmdAnimation" -> AnimationComponent (clips resolved by PmdClipResolver)
// `assets` must outlive the returned factory.
// ---------------------------------------------------------------------------
EntityFactory makeGameEntityFactory(const AssetDatabase &assets);
