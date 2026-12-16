// Tests for SubscriptionSet (engine/events/SubscriptionSet.h).
#include <doctest/doctest.h>

#include <optional>
#include <type_traits>

#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"

namespace engine
{
namespace
{
    struct Ping
    {
        int value;
    };

    struct Pong
    {
    };
}

TEST_SUITE("SubscriptionSet")
{
    TEST_CASE("added subscriptions stay subscribed")
    {
        EventBus bus;
        SubscriptionSet subs;
        int pings = 0;
        int pongs = 0;
        subs.add(bus.subscribe<Ping>([&](const Ping &) { ++pings; }));
        subs.add(bus.subscribe<Pong>([&](const Pong &) { ++pongs; }));
        bus.publish(Ping{1});
        bus.publish(Pong{});
        bus.dispatch();
        CHECK(pings == 1);
        CHECK(pongs == 1);
    }

    TEST_CASE("destroying the set unsubscribes all of them")
    {
        EventBus bus;
        int calls = 0;
        {
            SubscriptionSet subs;
            subs.add(bus.subscribe<Ping>([&](const Ping &) { ++calls; }));
            subs.add(bus.subscribe<Pong>([&](const Pong &) { ++calls; }));
        }
        bus.publish(Ping{1});
        bus.publish(Pong{});
        bus.dispatch();
        CHECK(calls == 0);
        CHECK(bus.subscriberCount<Ping>() == 0);
        CHECK(bus.subscriberCount<Pong>() == 0);
    }

    TEST_CASE("clear unsubscribes now, and the set can be added to again")
    {
        EventBus bus;
        SubscriptionSet subs;
        int calls = 0;
        subs.add(bus.subscribe<Ping>([&](const Ping &) { ++calls; }));
        subs.clear();
        CHECK(bus.subscriberCount<Ping>() == 0);

        subs.add(bus.subscribe<Ping>([&](const Ping &) { calls += 10; }));
        bus.publish(Ping{1});
        bus.dispatch();
        CHECK(calls == 10);
    }

    TEST_CASE("a handler may clear its own set during dispatch")
    {
        EventBus bus;
        SubscriptionSet subs;
        int calls = 0;
        subs.add(bus.subscribe<Ping>([&](const Ping &) { ++calls; subs.clear(); }));
        subs.add(bus.subscribe<Ping>([&](const Ping &) { calls += 10; }));
        bus.publish(Ping{1});
        bus.publish(Ping{2});
        bus.dispatch();
        CHECK(calls == 1); // the second handler and the second event reach no one
    }

    TEST_CASE("the set may outlive the bus")
    {
        SubscriptionSet subs;
        {
            EventBus bus;
            subs.add(bus.subscribe<Ping>([](const Ping &) {}));
        }
        subs.clear(); // no bus: a no-op
        CHECK(true);
    }

    TEST_CASE("SubscriptionSet is neither copyable nor movable")
    {
        CHECK_FALSE(std::is_copy_constructible_v<SubscriptionSet>);
        CHECK_FALSE(std::is_copy_assignable_v<SubscriptionSet>);
        CHECK_FALSE(std::is_move_constructible_v<SubscriptionSet>);
        CHECK_FALSE(std::is_move_assignable_v<SubscriptionSet>);
    }
}

} // namespace engine
