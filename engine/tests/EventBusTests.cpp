// Tests for EventBus and Subscription (engine/events/EventBus.h).
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "engine/events/EventBus.h"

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
        std::string text;
    };

    using Log = std::vector<std::string>;
}

TEST_SUITE("EventBus")
{
    TEST_CASE("publish only queues, dispatch delivers")
    {
        EventBus bus;
        std::vector<int> got;
        auto sub = bus.subscribe<Ping>([&](const Ping &e) { got.push_back(e.value); });

        bus.publish(Ping{1});
        CHECK(got.empty());
        CHECK(bus.pendingCount() == 1);

        bus.dispatch();
        CHECK(got == std::vector<int>{1});
        CHECK(bus.pendingCount() == 0);

        bus.dispatch();
        CHECK(got == std::vector<int>{1});
    }

    TEST_CASE("events are delivered in publish order, across event types")
    {
        EventBus bus;
        Log log;
        auto pings = bus.subscribe<Ping>([&](const Ping &e) { log.push_back("ping" + std::to_string(e.value)); });
        auto pongs = bus.subscribe<Pong>([&](const Pong &e) { log.push_back("pong:" + e.text); });

        bus.publish(Ping{1});
        bus.publish(Pong{"a"});
        bus.publish(Ping{2});
        bus.publish(Pong{"b"});
        bus.dispatch();

        CHECK(log == Log{"ping1", "pong:a", "ping2", "pong:b"});
    }

    TEST_CASE("every subscriber of a type receives each event, in subscription order")
    {
        EventBus bus;
        Log log;
        auto first = bus.subscribe<Ping>([&](const Ping &e) { log.push_back("first" + std::to_string(e.value)); });
        auto second = bus.subscribe<Ping>([&](const Ping &e) { log.push_back("second" + std::to_string(e.value)); });
        auto other = bus.subscribe<Pong>([&](const Pong &) { log.push_back("pong"); });

        bus.publish(Ping{1});
        bus.publish(Ping{2});
        bus.dispatch();

        CHECK(log == Log{"first1", "second1", "first2", "second2"});
        CHECK(bus.subscriberCount<Ping>() == 2);
        CHECK(bus.subscriberCount<Pong>() == 1);
    }

    TEST_CASE("events with no subscribers are dropped")
    {
        EventBus bus;
        bus.publish(Pong{"nobody"});
        bus.dispatch();
        CHECK(bus.pendingCount() == 0);

        std::vector<std::string> got;
        auto late = bus.subscribe<Pong>([&](const Pong &e) { got.push_back(e.text); });
        bus.dispatch();
        CHECK(got.empty());
    }

    TEST_CASE("destroying a Subscription unsubscribes")
    {
        EventBus bus;
        int calls = 0;
        {
            auto sub = bus.subscribe<Ping>([&](const Ping &) { ++calls; });
            bus.publish(Ping{1});
            bus.dispatch();
        }
        bus.publish(Ping{2});
        bus.dispatch();

        CHECK(calls == 1);
        CHECK(bus.subscriberCount<Ping>() == 0);
    }

    TEST_CASE("reset unsubscribes, and moving a Subscription keeps it alive")
    {
        EventBus bus;
        int calls = 0;
        Subscription moved;
        {
            Subscription original = bus.subscribe<Ping>([&](const Ping &) { ++calls; });
            CHECK(original.active());
            moved = std::move(original);
            CHECK_FALSE(original.active());
        }
        CHECK(moved.active());
        bus.publish(Ping{1});
        bus.dispatch();
        CHECK(calls == 1);

        moved.reset();
        CHECK_FALSE(moved.active());
        bus.publish(Ping{2});
        bus.dispatch();
        CHECK(calls == 1);
    }

    TEST_CASE("move-assigning over a live Subscription unsubscribes the old one")
    {
        EventBus bus;
        Log log;
        Subscription sub = bus.subscribe<Ping>([&](const Ping &) { log.push_back("old"); });
        sub = bus.subscribe<Ping>([&](const Ping &) { log.push_back("new"); });

        bus.publish(Ping{1});
        bus.dispatch();

        CHECK(log == Log{"new"});
    }

    TEST_CASE("a handler that unsubscribes itself during dispatch is not called again")
    {
        EventBus bus;
        int calls = 0;
        Subscription self;
        self = bus.subscribe<Ping>([&](const Ping &) {
            ++calls;
            self.reset(); // destroys nothing it is running from: removal is deferred
        });

        bus.publish(Ping{1});
        bus.publish(Ping{2});
        bus.dispatch();

        CHECK(calls == 1);
        CHECK(bus.subscriberCount<Ping>() == 0);
    }

    TEST_CASE("a handler that unsubscribes a later subscriber stops it for the current event too")
    {
        EventBus bus;
        Log log;
        Subscription second;
        auto first = bus.subscribe<Ping>([&](const Ping &) {
            log.push_back("first");
            second.reset();
        });
        second = bus.subscribe<Ping>([&](const Ping &) { log.push_back("second"); });

        bus.publish(Ping{1});
        bus.dispatch();

        CHECK(log == Log{"first"});
    }

    TEST_CASE("destroying a subscriber object from another handler during dispatch is safe")
    {
        struct Listener
        {
            Log &log;
            Subscription sub;
            Listener(EventBus &bus, Log &l) : log(l)
            {
                sub = bus.subscribe<Pong>([this](const Pong &e) { log.push_back("listener:" + e.text); });
            }
        };

        EventBus bus;
        Log log;
        auto listener = std::make_unique<Listener>(bus, log);
        auto killer = bus.subscribe<Ping>([&](const Ping &) { listener.reset(); });

        bus.publish(Pong{"a"});
        bus.publish(Ping{0});
        bus.publish(Pong{"b"});
        bus.dispatch();

        CHECK(log == Log{"listener:a"});
    }

    TEST_CASE("a subscription made during dispatch receives later events of the same round")
    {
        EventBus bus;
        Log log;
        Subscription late;
        auto first = bus.subscribe<Ping>([&](const Ping &e) {
            log.push_back("first" + std::to_string(e.value));
            if (!late.active())
                late = bus.subscribe<Ping>([&](const Ping &l) { log.push_back("late" + std::to_string(l.value)); });
        });

        bus.publish(Ping{1});
        bus.publish(Ping{2});
        bus.dispatch();

        // "late" was appended while Ping{1} was being delivered, so it gets Ping{1} as well.
        CHECK(log == Log{"first1", "late1", "first2", "late2"});
    }

    TEST_CASE("an event published during dispatch is delivered in the next round, after the current one")
    {
        EventBus bus;
        Log log;
        auto pings = bus.subscribe<Ping>([&](const Ping &e) {
            log.push_back("ping" + std::to_string(e.value));
            if (e.value == 1)
                bus.publish(Pong{"from-ping1"});
        });
        auto pongs = bus.subscribe<Pong>([&](const Pong &e) { log.push_back("pong:" + e.text); });

        bus.publish(Ping{1});
        bus.publish(Pong{"queued"});
        bus.publish(Ping{2});
        bus.dispatch();

        CHECK(log == Log{"ping1", "pong:queued", "ping2", "pong:from-ping1"});
        CHECK(bus.pendingCount() == 0);
    }

    TEST_CASE("the round cap stops a publish cascade and the rest is delivered on the next dispatch")
    {
        EventBus bus;
        std::vector<int> got;
        auto sub = bus.subscribe<Ping>([&](const Ping &e) {
            got.push_back(e.value);
            bus.publish(Ping{e.value + 1}); // endless cascade
        });

        bus.publish(Ping{0});
        bus.dispatch(3);
        CHECK(got == std::vector<int>{0, 1, 2});
        CHECK(bus.pendingCount() == 1);

        bus.dispatch(2);
        CHECK(got == std::vector<int>{0, 1, 2, 3, 4});
        CHECK(bus.pendingCount() == 1);

        sub.reset();
        bus.dispatch();
        CHECK(bus.pendingCount() == 0);
    }

    TEST_CASE("the default dispatch runs 4 rounds")
    {
        EventBus bus;
        int calls = 0;
        auto sub = bus.subscribe<Ping>([&](const Ping &e) {
            ++calls;
            bus.publish(Ping{e.value + 1});
        });
        bus.publish(Ping{0});
        bus.dispatch();
        CHECK(calls == 4);
    }

    TEST_CASE("a Subscription that outlives its bus is inert")
    {
        Subscription sub;
        {
            EventBus bus;
            sub = bus.subscribe<Ping>([](const Ping &) {});
            CHECK(sub.active());
        }
        CHECK_FALSE(sub.active());
        sub.reset(); // no bus to talk to: must not crash
    }

    TEST_CASE("a subscriber destroyed before the bus leaves the bus usable")
    {
        EventBus bus;
        Log log;
        {
            auto gone = bus.subscribe<Ping>([&](const Ping &) { log.push_back("gone"); });
        }
        auto stays = bus.subscribe<Ping>([&](const Ping &) { log.push_back("stays"); });

        bus.publish(Ping{1});
        bus.dispatch();

        CHECK(log == Log{"stays"});
    }

    TEST_CASE("a handler that throws: the exception propagates and the bus can dispatch again")
    {
        EventBus bus;
        bool fail = true;
        int calls = 0;
        auto sub = bus.subscribe<Ping>([&](const Ping &) {
            ++calls;
            if (fail)
                throw std::runtime_error("boom");
        });

        bus.publish(Ping{1});
        CHECK_THROWS_AS(bus.dispatch(), std::runtime_error);

        fail = false;
        bus.publish(Ping{2});
        bus.dispatch(); // would assert if still marked as dispatching
        CHECK(calls == 2);
    }

    TEST_CASE("event payloads are moved in and handed out by const reference")
    {
        EventBus bus;
        std::optional<std::string> seen;
        auto sub = bus.subscribe<Pong>([&](const Pong &e) { seen = e.text; });

        Pong pong{std::string(100, 'x')};
        bus.publish(std::move(pong));
        bus.dispatch();

        REQUIRE(seen.has_value());
        CHECK(seen->size() == 100);
    }
}

} // namespace engine
