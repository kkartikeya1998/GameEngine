#pragma once
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "pokemon_rpg/events/GameEvents.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/player/PlayerControlComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
namespace InteractionSystem
{
    // The candidate of one option of `target`'s interactable. Its menu label
    // is "<name>: <label>", the label falling back to the interaction id and
    // the name left out when empty.
    inline InteractionCandidate candidateOf(engine::EntityID target, const InteractableComponent &interactable,
                                            const InteractableComponent::Option &option)
    {
        const std::string &label = option.label.empty() ? option.interactionId : option.label;
        return InteractionCandidate{target, option.interactionId, interactable.targetKey,
                                    interactable.name.empty() ? label : interactable.name + ": " + label};
    }

    // Requests the press options (the default trigger) of every interactable
    // in reach. Free-movement world: no tile grid, so "in reach" means the
    // player's collision box (inflated by a small margin) overlaps the
    // interactable's collision box — not a facing-direction point check.
    // Candidates are ordered nearest entity first: the smallest distance
    // between box centres, ties to the lower entity id (S29, D39); then each
    // entity's options in order (D53). Entities come from the spatial index;
    // overlap is checked against their current components.
    inline void Update(engine::Registry &registry, const SpatialIndex &index, engine::EntityID player, engine::EventBus &events,
                       const PlayerControlComponent &control)
    {
        if (!control.interactRequested)
            return;

        auto *pos = registry.get<engine::PositionComponent>(player);
        auto *playerCollision = registry.get<engine::CollisionComponent>(player);
        if (!pos || !playerCollision)
        {
            LOG_TRACE("InteractionSystem: missing pos or collision component on player");
            return;
        }

        constexpr float kInteractMargin = 8.f; // px of "reach" beyond actual box contact

        engine::AABB playerBox = playerCollision->resolve(pos->x, pos->y);
        engine::AABB reachBox{
            playerBox.x - kInteractMargin,
            playerBox.y - kInteractMargin,
            playerBox.width + kInteractMargin * 2.f,
            playerBox.height + kInteractMargin * 2.f};
        const float px = playerBox.x + playerBox.width / 2.f;
        const float py = playerBox.y + playerBox.height / 2.f;

        // The index reports entities in ascending id order, so a stable sort
        // by distance keeps the lower id first on a tie.
        std::vector<std::pair<float, engine::EntityID>> inReach;
        index.query(reachBox, [&](engine::EntityID candidate)
        {
            const auto *interactable = registry.get<InteractableComponent>(candidate);
            if (candidate == player || !interactable)
                return false;
            const auto *cPos = registry.get<engine::PositionComponent>(candidate);
            const auto *cCollision = registry.get<engine::CollisionComponent>(candidate);
            if (!cPos || !cCollision)
                return false; // an Interactable with no collision box can't be reached this way

            const engine::AABB box = cCollision->resolve(cPos->x, cPos->y);
            if (!reachBox.intersects(box))
                return false;
            const float dx = box.x + box.width / 2.f - px;
            const float dy = box.y + box.height / 2.f - py;
            inReach.emplace_back(dx * dx + dy * dy, candidate);
            return false;
        });
        std::stable_sort(inReach.begin(), inReach.end(),
                         [](const auto &a, const auto &b) { return a.first < b.first; });

        InteractionRequested request{player, {}};
        for (const auto &[distSq, target] : inReach)
        {
            const auto &interactable = *registry.get<InteractableComponent>(target);
            for (const InteractableComponent::Option &option : interactable.options)
                if (option.trigger == InteractableComponent::Trigger::Press) // a Touch one is started by walking in
                    request.candidates.push_back(candidateOf(target, interactable, option));
        }
        // Published after the query: handlers may change the registry.
        if (!request.candidates.empty())
            events.publish(std::move(request));
    }

    // Publishes InteractionRequested with one candidate when the player's box
    // enters the zone of an armed option with `trigger` (the enter rule of
    // TriggerContact, per option: a player who arrived inside must leave
    // first): the entity's box, inflated by the option's radius for
    // Proximity. Of several entered in one step, the lowest entity id wins,
    // and of its options the first. A request while a script runs is dropped
    // by the director, as a press is; the player has to leave and come back
    // (D48).
    inline void requestEntered(engine::Registry &registry, engine::EntityID player, engine::EventBus &events,
                               InteractableComponent::Trigger trigger)
    {
        const std::optional<engine::AABB> playerBox = TriggerContacts::boxOf(registry, player);
        if (!playerBox)
            return;

        engine::EntityID hit = engine::NullEntity;
        std::size_t hitOption = 0;
        // Reads and writes components only, so iterating with each is safe.
        registry.each<InteractableComponent>([&](engine::EntityID id, InteractableComponent &interactable)
        {
            if (id == player)
                return;
            const std::optional<engine::AABB> box = TriggerContacts::boxOf(registry, id);
            if (!box)
                return; // a trigger without a box never fires
            std::optional<std::size_t> entered;
            for (std::size_t i = 0; i < interactable.options.size(); ++i)
            {
                InteractableComponent::Option &option = interactable.options[i];
                if (option.trigger != trigger)
                    continue;
                const float r = trigger == InteractableComponent::Trigger::Proximity ? option.radius : 0.f;
                const engine::AABB zone{box->x - r, box->y - r, box->width + 2.f * r, box->height + 2.f * r};
                if (TriggerContacts::enter(option.contact, playerBox->intersects(zone)) && !entered)
                    entered = i;
            }
            if (entered && (hit == engine::NullEntity || id.index < hit.index ||
                            (id.index == hit.index && id.generation < hit.generation)))
            {
                hit = id;
                hitOption = *entered;
            }
        });
        if (hit == engine::NullEntity)
            return;
        const auto &interactable = *registry.get<InteractableComponent>(hit);
        const InteractableComponent::Option &option = interactable.options[hitOption];
        LOG_DEBUG("InteractionSystem: entered -> " + option.interactionId);
        events.publish(InteractionRequested{player, {candidateOf(hit, interactable, option)}});
    }

    // Touch options: the player walks into the entity's box.
    inline void UpdateTouch(engine::Registry &registry, engine::EntityID player, engine::EventBus &events)
    {
        requestEntered(registry, player, events, InteractableComponent::Trigger::Touch);
    }

    // Proximity options: the player comes within the option's radius of the
    // entity's box, which may be solid (B05, D53).
    inline void UpdateProximity(engine::Registry &registry, engine::EntityID player, engine::EventBus &events)
    {
        requestEntered(registry, player, events, InteractableComponent::Trigger::Proximity);
    }
}

} // namespace pokemon_rpg
