#pragma once

#include <string>

#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// World events: scene changes (GameSession). Published on PokemonGame's EventBus and
// delivered in PokemonGame::onFrameEnd, every frame, whichever state is on
// top (D5). Facts (past tense) report a change that already happened;
// handlers never repeat it (D1). Every event has a producer.
// ---------------------------------------------------------------------------

// GameSession, after a requested map change was applied at the end of tick:
// the registry was cleared and the scene sceneId loaded, so every EntityID from before is
// dead. player and camera are the new ids (the same as GameSession::player()
// and camera()). Subscribers drop any id they kept.
struct MapLoaded { std::string sceneId; engine::EntityID player; engine::EntityID camera; };

} // namespace pokemon_rpg
