#pragma once
// Collects events from an EventBus in tests.
#include <vector>

#include "engine/events/EventBus.h"
#include "pokemon_rpg/events/GameEvents.h"

namespace pokemon_rpg
{
namespace TestEvents
{
    // Dispatches the bus and returns the delivered events of type E. Events of
    // other types are delivered to their subscribers (or dropped), as in a frame.
    template <class E>
    std::vector<E> drain(engine::EventBus &bus)
    {
        std::vector<E> out;
        engine::Subscription sub = bus.subscribe<E>([&out](const E &e) { out.push_back(e); });
        bus.dispatch();
        return out;
    }
}

} // namespace pokemon_rpg
