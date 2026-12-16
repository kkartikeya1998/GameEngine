#pragma once

#include <string>
#include <utility>
#include <vector>

#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
/// @file
/// Interaction events: requests to start an interaction script
/// (InteractionSystem, InteractionEffect), and what a script shows (StepHandlers). Published on PokemonGame's EventBus
/// and delivered in PokemonGame::onFrameEnd, every frame, whichever state is on
/// top (D5). InteractionRequested is a request from interaction detection to
/// the interaction runner, not a fact. Facts (past tense) report a change that
/// already happened; handlers never repeat it (D1). Every event has a producer.

/// One interaction the actor could start: `interactionId` about `target`.
/// targetKey is the target's InteractableComponent::targetKey (empty = not
/// tracked). label is the text of a pick menu, "<name>: <option label>" (empty
/// = the interaction id).
struct InteractionCandidate { engine::EntityID target; std::string interactionId; std::string targetKey; std::string label; };

/// InteractionSystem: the player pressed interact with interactables in reach,
/// walked into a touch one, or came near a proximity one; InteractionEffect:
/// an item starts a script.
/// candidates are in order of preference: nearest entity first, then option
/// order (D53). The director runs one, or lets the player pick.
struct InteractionRequested
{
    engine::EntityID actor;
    std::vector<InteractionCandidate> candidates;

    /// A request with one candidate.
    static InteractionRequested one(engine::EntityID actor, engine::EntityID target, std::string interactionId,
                                    std::string targetKey = {}, std::string label = {})
    {
        return {actor, {InteractionCandidate{target, std::move(interactionId), std::move(targetKey), std::move(label)}}};
    }
};

/// StepHandlers' "alert" step: `entity` (the interaction's target) noticed the
/// actor, and the script waits `seconds` before its next step. FeedbackPopups
/// shows the "!" above it for that long.
struct Alerted
{
    engine::EntityID entity;
    float seconds = 0.f;
};

} // namespace pokemon_rpg
