#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

// ---------------------------------------------------------------------------
// EventBus — typed publish/subscribe for facts (ARCHITECTURE §4.3, §6).
//
//   auto sub = bus.subscribe<ItemGranted>([this](const ItemGranted &e) { ... });
//   bus.publish(ItemGranted{...});   // queued, never delivered re-entrantly
//   bus.dispatch();                  // once per frame, by the bus's owner
//
// Delivery
//   - publish() only queues. dispatch() delivers in rounds: a round delivers
//     everything queued before it started, in publish order across all event
//     types. Events published by a handler go to the next round. At most
//     maxRounds rounds run; anything still queued then waits for the next
//     dispatch() (logged once as a warning: handlers keep publishing).
//   - An event goes to the subscribers of its type at the moment it is
//     delivered, in subscription order. Events of a type nobody subscribes to
//     are delivered to no one and dropped.
//   - dispatch() is not re-entrant (a handler calling it asserts).
//
// Subscriptions
//   - Subscription is a move-only RAII handle: destroying or reset()ting it
//     unsubscribes. That is safe at any time, including from inside a handler
//     during dispatch (the handler, even its own, is never called again), and
//     after the bus itself is gone.
//   - A subscription made during dispatch receives events delivered after it,
//     including later events of the current round.
//   - Keep a Subscription as a member of the object whose `this` the handler
//     captures (ARCHITECTURE §7.6).
//
// Not thread-safe: one thread publishes, subscribes and dispatches.
// ---------------------------------------------------------------------------

namespace EventBusDetail
{
    struct Core;
}

class [[nodiscard]] Subscription
{
public:
    Subscription() = default;
    ~Subscription();

    Subscription(Subscription &&other) noexcept;
    Subscription &operator=(Subscription &&other) noexcept;
    Subscription(const Subscription &) = delete;
    Subscription &operator=(const Subscription &) = delete;

    // Unsubscribes now; a no-op if already empty or the bus is gone.
    void reset();

    // True while it holds a subscription and the bus still exists.
    bool active() const;

private:
    friend class EventBus;
    Subscription(std::weak_ptr<EventBusDetail::Core> core, std::type_index type, uint64_t id)
        : core_(std::move(core)), type_(type), id_(id) {}

    std::weak_ptr<EventBusDetail::Core> core_;
    std::type_index type_ = typeid(void);
    uint64_t id_ = 0;
};

namespace EventBusDetail
{
    // One channel per event type: its subscribers and its queued events.
    struct ChannelBase
    {
        virtual ~ChannelBase() = default;
        virtual void unsubscribe(uint64_t id) = 0;
        virtual void beginRound() = 0;            // move the queue into the round's batch
        virtual void deliverNext() = 0;           // deliver the batch's next event
        virtual void endRound() = 0;              // drop the batch, compact removed subscribers
        virtual std::size_t subscriberCount() const = 0;
    };

    template <class E>
    struct Channel final : ChannelBase
    {
        struct Slot
        {
            uint64_t id;
            std::function<void(const E &)> fn;
            bool active = true;
        };

        // unique_ptr slots: a handler running from a Slot stays put even if
        // another handler subscribes (and the vector reallocates).
        std::vector<std::unique_ptr<Slot>> slots;
        std::vector<E> queued;
        std::vector<E> batch;
        std::size_t next = 0;
        int delivering = 0; // >0 while an event of this type is being delivered

        void unsubscribe(uint64_t id) override
        {
            for (auto &slot : slots)
                if (slot->id == id)
                    slot->active = false; // erased in compact(), never while delivering
            compact();
        }

        void beginRound() override
        {
            batch = std::move(queued);
            queued.clear();
            next = 0;
        }

        void deliverNext() override
        {
            const E &event = batch[next++];
            ++delivering;
            struct Guard
            {
                Channel &channel;
                ~Guard()
                {
                    --channel.delivering;
                    channel.compact();
                }
            } guard{*this};

            for (std::size_t i = 0; i < slots.size(); ++i) // size re-read: late subscribers get this event too
            {
                Slot *slot = slots[i].get();
                if (slot->active)
                    slot->fn(event);
            }
        }

        void endRound() override
        {
            batch.clear();
            next = 0;
        }

        std::size_t subscriberCount() const override
        {
            std::size_t count = 0;
            for (const auto &slot : slots)
                if (slot->active)
                    ++count;
            return count;
        }

        void compact()
        {
            if (delivering > 0)
                return;
            std::erase_if(slots, [](const std::unique_ptr<Slot> &slot) { return !slot->active; });
        }
    };

    struct Core
    {
        std::unordered_map<std::type_index, std::unique_ptr<ChannelBase>> channels;
        std::vector<ChannelBase *> order; // one entry per queued event, in publish order
        uint64_t nextId = 1;
        bool dispatching = false;
        bool capWarned = false;

        template <class E>
        Channel<E> &channel()
        {
            auto &entry = channels[std::type_index(typeid(E))];
            if (!entry)
                entry = std::make_unique<Channel<E>>();
            return static_cast<Channel<E> &>(*entry);
        }
    };
}

class EventBus
{
public:
    EventBus() : core_(std::make_shared<EventBusDetail::Core>()) {}

    EventBus(const EventBus &) = delete;
    EventBus &operator=(const EventBus &) = delete;

    template <class E>
    [[nodiscard]] Subscription subscribe(std::function<void(const E &)> handler)
    {
        static_assert(std::is_same_v<E, std::decay_t<E>>, "subscribe to the plain event type");
        auto &channel = core_->channel<E>();
        const uint64_t id = core_->nextId++;
        channel.slots.push_back(std::make_unique<typename EventBusDetail::Channel<E>::Slot>(
            typename EventBusDetail::Channel<E>::Slot{id, std::move(handler)}));
        return Subscription(core_, std::type_index(typeid(E)), id);
    }

    template <class E>
    void publish(E event)
    {
        auto &channel = core_->channel<E>();
        channel.queued.push_back(std::move(event));
        core_->order.push_back(&channel);
    }

    // Delivers queued events, in at most maxRounds rounds (see the header comment).
    void dispatch(int maxRounds = 4);

    // Events queued and not yet delivered.
    std::size_t pendingCount() const { return core_->order.size(); }

    template <class E>
    std::size_t subscriberCount() const
    {
        auto it = core_->channels.find(std::type_index(typeid(E)));
        return it == core_->channels.end() ? 0 : it->second->subscriberCount();
    }

private:
    std::shared_ptr<EventBusDetail::Core> core_; // shared only so Subscriptions can tell the bus is gone
};
