#pragma once

#include <string>

#include "engine/ecs/EntityID.h"

// ---------------------------------------------------------------------------
// The game's events, published on PokemonGame's EventBus and delivered in
// PokemonGame::OnFrameEnd, every frame, whichever state is on top (D5).
//
// Facts (past tense) report a change that already happened; handlers never
// repeat it (D1). InteractionRequested is a request from interaction
// detection to the interaction runner. Every event has a producer.
// ---------------------------------------------------------------------------

// InteractionSystem: the player pressed interact next to an interactable.
struct InteractionRequested { EntityID actor; EntityID target; std::string interactionId; };

// DialogueState: the dialogue was confirmed or dismissed (published before it pops).
struct DialogueFinished {};

// InteractionManager's battle stub: a battle step finished.
struct BattleFinished {};

// InventoryService::grant: `quantity` of itemId was added to owner's inventory.
struct ItemGranted { EntityID owner; std::string itemId; int quantity; };

// InventoryService::use: one itemId was removed from owner's inventory and applied.
struct ItemUsed { EntityID owner; std::string itemId; };

// GameSession, after a requested map change was applied at the end of tick:
// the registry was cleared and mapId loaded, so every EntityID from before is
// dead. player and camera are the new ids (the same as GameSession::player()
// and camera()). Subscribers drop any id they kept.
struct MapLoaded { int mapId; EntityID player; EntityID camera; };
