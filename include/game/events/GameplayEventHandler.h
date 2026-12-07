#pragma once

#include "engine/events/EventQueue.h"
#include "game/events/GameEvents.h"

class InteractionManager;

// GameplayEventHandler — drains the game's EventQueue each gameplay frame.
// Session-scoped: constructed in GameplayState::OnEnter() after the
// InteractionManager it forwards to, and destroyed before it in OnExit().
class GameplayEventHandler
{
public:
    GameplayEventHandler(EventQueue<GameEvent>& events, InteractionManager& interactions);

    void Process();

private:
    EventQueue<GameEvent>& events_;
    InteractionManager& interactions_;

    void Handle(ItemConsumed& e);
    void Handle(ItemPickedUp& e);
    void Handle(InteractionRequested& e);
    void Handle(DialogueFinished& e);
    void Handle(BattleFinished& e);
    void Handle(PlayerJumped& e);
    void Handle(InventoryOpened& e);
    void Handle(GamePaused& e);
    void Handle(GameResumed& e);
};