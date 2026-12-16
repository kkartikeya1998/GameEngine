#pragma once

#include <utility>
#include <vector>

#include "engine/events/EventBus.h"

namespace engine
{
/// @file
/// SubscriptionSet — the subscriptions of one object, released together
/// (ARCHITECTURE §7.6, restructure §4.2).

/// The EventBus subscriptions of the object whose `this` their handlers
/// capture. Destroying it, or clear(), unsubscribes them all.
///
///     subs_.add(events.subscribe<MapLoaded>([this](const MapLoaded &) { abort(); }));
///
/// **Declare it last** in that object: members are destroyed in reverse
/// order, so the handlers are gone before any member they reach. Not copyable
/// and not movable: the handlers point at the object that holds it.
///
/// Like Subscription, safe to clear or destroy at any time, also from inside a
/// handler during dispatch and after the bus is gone.
class SubscriptionSet
{
public:
    SubscriptionSet() = default;
    SubscriptionSet(const SubscriptionSet &) = delete;
    SubscriptionSet &operator=(const SubscriptionSet &) = delete;

    /// Keeps `subscription` until clear() or destruction.
    void add(Subscription subscription) { subs_.push_back(std::move(subscription)); }

    /// Unsubscribes every subscription now. The set can be added to again.
    void clear() { subs_.clear(); }

private:
    std::vector<Subscription> subs_;
};

} // namespace engine
