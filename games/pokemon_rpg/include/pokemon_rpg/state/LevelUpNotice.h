#pragma once

#include <optional>

#include "engine/events/SubscriptionSet.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"

namespace engine { class EventBus; }

namespace pokemon_rpg
{
class GameSession;

/// @file LevelUpNotice.h
/// The HUD's "Lv. N!" after the player levels up: GameplayState owns one per session.

/// Subscribes to LeveledUp and PartyChanged for as long as it lives. When the entity that
/// levelled up is the session's player (at delivery), the notice starts
/// again for that level, for kSeconds of update() time; a level up of any
/// other entity shows nothing. It ends when another of the team leads
/// (PartyChanged), as the HUD shows that one then. PlayerHudRenderer draws it beside the exp bar
/// (not over the creature, where the "+N Exp" popup is).
/// Not copyable and not movable (its handlers capture `this`).
class LevelUpNotice
{
public:
    /// How long a notice shows, in seconds.
    static constexpr float kSeconds = 1.5f;

    /// Subscribes to `events`. `session` must outlive this object: GameplayState
    /// makes it after its session and destroys it before. The subscription is
    /// released on destruction, also if `events` is gone.
    LevelUpNotice(engine::EventBus &events, const GameSession &session);

    /// Advances the notice by `dt` seconds. GameplayState calls it from its
    /// update, so the notice waits while an overlay freezes gameplay.
    void update(float dt);

    /// The notice to draw this frame, or none.
    std::optional<PlayerHudRenderer::Notice> shown() const;

private:
    const GameSession &session_; // GameplayState's: made before this object and destroyed after it
    int level_ = 0;
    float elapsed_ = kSeconds; // kSeconds or more: nothing shown
    engine::SubscriptionSet subs_; // last: the handlers go before the members they reach
};

} // namespace pokemon_rpg
