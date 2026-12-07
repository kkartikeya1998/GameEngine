#include "game/events/GameplayEventHandler.h"

#include "game/ecs/interaction/InteractionManager.h"

GameplayEventHandler::GameplayEventHandler(EventQueue<GameEvent>& events, InteractionManager& interactions)
    : events_(events), interactions_(interactions)
{
}

void GameplayEventHandler::Process()
{
    events_.Drain([this](auto& event) { Handle(event); });
}

// Facts (D1): InventoryService already changed the inventory before pushing
// these. Handlers may react (popups, sounds) but never add or remove items.
void GameplayEventHandler::Handle(ItemConsumed&) {}
void GameplayEventHandler::Handle(ItemPickedUp&) {}

void GameplayEventHandler::Handle(InteractionRequested& e) { interactions_.HandleRequested(e); }
void GameplayEventHandler::Handle(DialogueFinished&)       { interactions_.HandleDialogueFinished({}); }
void GameplayEventHandler::Handle(BattleFinished&)         { interactions_.HandleBattleFinished({}); }
void GameplayEventHandler::Handle(PlayerJumped&)     {}
void GameplayEventHandler::Handle(InventoryOpened&)  {}
void GameplayEventHandler::Handle(GamePaused&)       {}
void GameplayEventHandler::Handle(GameResumed&)      {}