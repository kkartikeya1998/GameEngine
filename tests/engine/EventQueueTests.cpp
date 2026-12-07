// Characterization tests for EventQueue (engine/events/EventQueue.h).
#include <doctest/doctest.h>

#include <string>
#include <variant>
#include <vector>

#include "engine/events/EventQueue.h"

namespace
{
    struct Ping
    {
        int value = 0;
    };

    struct Note
    {
        std::string text;
    };

    using TestEvent = std::variant<Ping, Note>;

    // Records every delivered event as a string, in delivery order.
    struct Recorder
    {
        std::vector<std::string> *out;
        void operator()(const Ping &p) const { out->push_back("ping:" + std::to_string(p.value)); }
        void operator()(const Note &n) const { out->push_back("note:" + n.text); }
    };
}

TEST_SUITE("EventQueue")
{
    TEST_CASE("Drain on an empty queue calls nothing")
    {
        EventQueue<TestEvent> queue;
        std::vector<std::string> seen;
        queue.Drain(Recorder{&seen});
        CHECK(seen.empty());
    }

    TEST_CASE("Drain delivers every event in push order, dispatching on the variant alternative")
    {
        EventQueue<TestEvent> queue;
        queue.Push(Ping{1});
        queue.Push(Note{"a"});
        queue.Push(Ping{2});

        std::vector<std::string> seen;
        queue.Drain(Recorder{&seen});

        CHECK(seen == std::vector<std::string>{"ping:1", "note:a", "ping:2"});
    }

    TEST_CASE("Drain empties the queue")
    {
        EventQueue<TestEvent> queue;
        queue.Push(Ping{1});

        std::vector<std::string> seen;
        queue.Drain(Recorder{&seen});
        queue.Drain(Recorder{&seen});

        CHECK(seen.size() == 1);
    }

    TEST_CASE("events pushed during Drain arrive in the next Drain, not the current one")
    {
        EventQueue<TestEvent> queue;
        queue.Push(Ping{1});

        std::vector<std::string> seen;
        auto handler = [&](const auto &event)
        {
            using E = std::decay_t<decltype(event)>;
            if constexpr (std::is_same_v<E, Ping>)
            {
                seen.push_back("ping:" + std::to_string(event.value));
                queue.Push(Note{"from-ping-" + std::to_string(event.value)});
            }
            else
            {
                seen.push_back("note:" + event.text);
            }
        };

        queue.Drain(handler);
        CHECK(seen == std::vector<std::string>{"ping:1"});

        queue.Drain(handler);
        CHECK(seen == std::vector<std::string>{"ping:1", "note:from-ping-1"});

        queue.Drain(handler);
        CHECK(seen.size() == 2);
    }
}
