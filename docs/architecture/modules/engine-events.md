# engine-events

Folders: `engine/include/engine/events`, `engine/src/events`.

## 1. Overview

`EventBus` is a typed publish/subscribe queue for **facts** (something that happened). Commands are method calls,
not events. `publish` only queues; `dispatch()` delivers, once per frame, by the bus's owner. Handlers are never
called re-entrantly from `publish`. The engine knows no event types: the game defines them as plain structs
([game-events](game-events.md)).

## 2. Important types

| Type | Role |
|---|---|
| `EventBus` | `subscribe<E>(handler)` → `Subscription`, `publish(E)`, `dispatch(maxRounds = 4)`, `pendingCount`, `subscriberCount<E>`. Not copyable. |
| `Subscription` | Move-only RAII handle. Destroying or `reset()`ting it unsubscribes, at any time, even inside a handler and after the bus is gone. |
| `SubscriptionSet` | The subscriptions of one object: `add(Subscription)`, `clear()`; destroying it unsubscribes them all. Not copyable or movable. |
| `detail::Core` | The shared state: one channel per event type, the queue order across types, the dispatching flag. |
| `detail::Channel<E>` | The subscribers (slots) and queued events of type `E`. |

## 3. Class relationships

```mermaid
classDiagram
    class EventBus {
        +subscribe~E~(function) Subscription
        +publish~E~(E)
        +dispatch(int)
        +pendingCount() size_t
        -core_ shared_ptr~Core~
    }
    class Core {
        +channels unordered_map~type_index, unique_ptr~
        +order vector~ChannelBase_ptr~
        +dispatching bool
    }
    class ChannelBase {
        <<interface>>
        +beginRound()*
        +deliverNext()*
        +endRound()*
        +unsubscribe(uint64_t)*
    }
    class Channel~E~ {
        +slots vector~unique_ptr~Slot~~
    }
    class Subscription {
        +reset()
        +active() bool
        -core_ weak_ptr~Core~
        -id_ uint64_t
    }

    EventBus "1" *-- "1" Core : shared_ptr, the only strong owner
    Core "1" *-- "0..*" ChannelBase : unique_ptr per event type
    ChannelBase <|-- Channel~E~
    Subscription --> Core : weak_ptr
```

## 4. Ownership and lifetime

- The bus is the only strong owner of its `Core`; subscriptions hold a `weak_ptr`, so a subscription outliving the
  bus unsubscribes as a no-op.
- The rule for handlers that capture `this`: keep the subscriptions in a `SubscriptionSet` member of that object,
  declared last, so they are released first. The game's directors and services, `FeedbackPopups` and `FlappySession`
  do this (`subs_`).
- In the game, `PokemonGame` owns the bus (`events_`), so it outlives every state and session that subscribes.

## 5. Runtime flow

```mermaid
sequenceDiagram
    participant P as "producer (system, service)"
    participant Bus as "EventBus"
    participant Owner as "PokemonGame::onFrameEnd"
    participant H as "subscriber"

    P->>Bus: publish(ItemGranted)
    Note over Bus: queued in publish order across all types
    Owner->>Bus: dispatch()
    loop "round (at most maxRounds)"
        Bus->>H: deliver each event queued before the round, in order
        H->>Bus: publish(...) goes to the next round
    end
    Note over Bus: still queued after maxRounds waits for the next dispatch (warned once)
```

- An event goes to the subscribers of its type at the moment it is delivered, in subscription order. An event nobody
  subscribes to is dropped.
- A subscription made during dispatch receives later deliveries, including later events of the current round.
- `dispatch()` from inside a handler asserts.

## 6. Source references

| Topic | File |
|---|---|
| Delivery and subscription rules (header comment), channels | `engine/include/engine/events/EventBus.h` |
| `dispatch`, `Subscription` | `engine/src/events/EventBus.cpp` |
| `SubscriptionSet` | `engine/include/engine/events/SubscriptionSet.h` |
| Behaviour tests | `engine/tests/EventBusTests.cpp`, `engine/tests/SubscriptionSetTests.cpp` |
