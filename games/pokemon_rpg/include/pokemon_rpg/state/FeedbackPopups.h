#pragma once

#include "engine/events/SubscriptionSet.h"

namespace engine { class EventBus; }

namespace pokemon_rpg
{
class GameSession;

/// @file FeedbackPopups.h
/// The popups and markers that show gameplay facts over the world (R13): GameplayState owns one per session.

/// Subscribes to three events for as long as it lives, and turns each into a
/// popup or a marker above the entity the event names:
/// - CombatantDamaged: GameSession::popUp of the damage number, text and colour
///   from DamagePopup::of (B08), and GameSession::showHit of the move's hit
///   effect on the target's body (docs/15_move_effects);
/// - ExperienceGained: GameSession::popUp of "+N Exp", light blue (E05);
/// - Alerted: GameSession::mark of a yellow "!" over the entity's head (its
///   health bar's anchor, HealthBarRenderer::anchorHeight), held for the
///   event's seconds; it follows the head up a jump.
/// A level up is not a popup here: LevelUpNotice shows it in the HUD, so it
/// doesn't cover the "+N Exp" line.
/// The popups appear when the bus dispatches the event, not when it is published.
/// Not copyable and not movable (its handlers capture `this`).
class FeedbackPopups
{
public:
    /// Subscribes to `events`. `session` must outlive this object:
    /// GameplayState makes it after its session and destroys it before.
    /// The subscriptions are released on destruction, also if `events` is gone.
    FeedbackPopups(engine::EventBus &events, GameSession &session);

private:
    GameSession &session_;     // GameplayState's: made before this object and destroyed after it
    engine::SubscriptionSet subs_; // last: the handlers go before the members they reach
};

} // namespace pokemon_rpg
