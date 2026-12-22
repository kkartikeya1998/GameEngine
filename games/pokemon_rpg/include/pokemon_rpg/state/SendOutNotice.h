#pragma once

#include <optional>
#include <string>
#include <vector>

#include "engine/events/SubscriptionSet.h"
#include "pokemon_rpg/state/SendOutNoticeRenderer.h"

namespace engine { class AssetDatabase; }
namespace engine { class EventBus; }

namespace pokemon_rpg
{
/// @file SendOutNotice.h
/// The line at the next Pokemon of a led team (trainer_battle T06b) or of the player's (wild_pokemon WP12): BattleState owns one, so a line goes with its battle.

/// Subscribes to OpponentSentOut and PlayerSentOut for as long as it lives, and shows a line with the species'
/// name of the one sent out for kSeconds of update() time. Those sent out at
/// once (no update() between their events) are shown together; a later one
/// replaces them. The fight goes on meanwhile. Nothing at the leader, which no
/// event announces, and nothing at a wild reserve that joins in the open world.
/// Not copyable and not movable (its handler captures `this`).
class SendOutNotice
{
public:
    /// How long a notice shows, in seconds.
    static constexpr float kSeconds = 2.f;

    /// Subscribes to `events`. `assets` (the species' names) must outlive this object;
    /// it is PokemonGame's. The subscription is released on destruction, also
    /// if `events` is gone.
    SendOutNotice(engine::EventBus &events, const engine::AssetDatabase &assets);

    /// Advances the notice by `dt` seconds. BattleState calls it from its
    /// update, so the notice waits while an overlay freezes the battle.
    void update(float dt);

    /// The notice to draw this frame, or none. Its lines are valid until the
    /// next update or event.
    std::optional<SendOutNoticeRenderer::Notice> shown() const;

private:
    void show(std::string line);

    const engine::AssetDatabase &assets_; // PokemonGame's: outlives every state
    std::vector<std::string> lines_;
    float elapsed_ = kSeconds; // kSeconds or more: nothing shown
    engine::SubscriptionSet subs_; // last: the handler goes before the members it reaches
};

} // namespace pokemon_rpg
