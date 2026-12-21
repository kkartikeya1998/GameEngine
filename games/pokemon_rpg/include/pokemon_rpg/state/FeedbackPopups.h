#pragma once

#include "engine/ecs/EntityID.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/math/Vec2.h"

namespace engine { class AssetDatabase; }
namespace engine { class EventBus; }

namespace pokemon_rpg
{
class GameSession;
struct HealthBarConfig;
namespace DamagePopup { struct HitFacts; }

/// @file FeedbackPopups.h
/// The popups and markers that show gameplay facts over the world (R13): GameplayState owns one per session.

/// Subscribes to six events for as long as it lives, and turns each into a
/// popup or a marker above the entity the event names:
/// - CombatantDamaged: GameSession::popUp of the damage number and of the line
///   below it, each if DamagePopup::of has one (B08, EI04), just above the
///   target's health bar, and GameSession::showHit of the move's hit
///   effect on the target's body (docs/15_move_effects);
/// - MoveHadNoEffect: "No effect" in the same place, without the move's hit effect (D193);
/// - ExperienceGained: GameSession::popUp of "+N Exp", light blue (E05);
/// - ItemGranted: GameSession::popUp of "+N <item's name>", pale yellow, over the
///   owner: picked up or given by a script (D188). Nothing if the owner is in no place;
/// - PokemonCaught: "Caught Mareep!", pale yellow, over the place where it stood;
/// - ThrowRefused: "No Pokeballs left" or "Your team is full", white, over who would have thrown;
/// - Alerted: GameSession::mark of a yellow "!" over the entity's head (its
///   health bar's anchor, headHeight), held for the
///   event's seconds; it follows the head up a jump.
/// A level up is not a popup here: LevelUpNotice shows it in the HUD, so it
/// doesn't cover the "+N Exp" line.
/// The popups appear when the bus dispatches the event, not when it is published.
/// Not copyable and not movable (its handlers capture `this`).
class FeedbackPopups
{
public:
    /// Subscribes to `events`. `assets` (the items' names) and `bar` (GameConfig's, how high
    /// a health bar is) outlive every state. `session` must outlive this object:
    /// GameplayState makes it after its session and destroys it before.
    /// The subscriptions are released on destruction, also if `events` is gone.
    FeedbackPopups(engine::EventBus &events, GameSession &session, const engine::AssetDatabase &assets,
                   const HealthBarConfig &bar);

private:
    /// The popup of a hit on `target`, over its health bar: DamagePopup::of's number and line.
    /// `position` and `head` are the event's, as the target may be gone by now.
    void popUpHit(engine::EntityID target, engine::Vec2f position, float head, const DamagePopup::HitFacts &facts);

    GameSession &session_;     // GameplayState's: made before this object and destroyed after it
    const engine::AssetDatabase &assets_; // the engine's, immutable
    const HealthBarConfig &bar_; // PokemonGame's, in its GameConfig
    engine::SubscriptionSet subs_; // last: the handlers go before the members they reach
};

} // namespace pokemon_rpg
