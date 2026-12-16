#pragma once

#include "engine/events/SubscriptionSet.h"

namespace engine { class EventBus; }

namespace pokemon_rpg
{
class GameSession;
struct GameConfig;

/// @file FeedbackPopups.h
/// The popups that show gameplay facts over the world (R13): GameplayState owns one per session.

/// Subscribes to three events for as long as it lives, and turns each into a
/// GameSession::popUp above the entity the event names:
/// - CombatantDamaged: the damage number, text and colour from DamagePopup::of (B08);
/// - ExperienceGained: "+N Exp", light blue (E05);
/// - LeveledUp: "Lv. N!", gold, a quarter tile higher than the event's position,
///   so it sits above the exp line (E05).
/// The popups appear when the bus dispatches the event, not when it is published.
/// Not copyable and not movable (its handlers capture `this`).
class FeedbackPopups
{
public:
    /// Subscribes to `events`. `session` and `config` must outlive this object:
    /// GameplayState makes it after its session and destroys it before.
    /// The subscriptions are released on destruction, also if `events` is gone.
    FeedbackPopups(engine::EventBus &events, GameSession &session, const GameConfig &config);

private:
    GameSession &session_;     // GameplayState's: made before this object and destroyed after it
    const GameConfig &config_; // PokemonGame's: the tile size
    engine::SubscriptionSet subs_; // last: the handlers go before the members they reach
};

} // namespace pokemon_rpg
