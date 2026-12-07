#pragma once

#include "engine/input/InputManager.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/state/StateMachine.h"
#include "engine/state/IGameState.h"
#include "engine/events/EventQueue.h"
#include "engine/time/GameClock.h"

template <typename T>
struct GameServices
{
    InputManager& input;
    AssetDatabase& assets;
    StateMachine<IGameState>& states;
    EventQueue<T>& events;
    const GameClock& clock;
};