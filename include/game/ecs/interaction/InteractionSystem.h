#pragma once
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "game/events/GameEvents.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/logging/Logger.h"
#include "game/world/SpatialIndex.h"

namespace InteractionSystem
{
    // The candidate of one option of `target`'s interactable. Its menu label
    // is "<name>: <label>", the label falling back to the interaction id and
    // the name left out when empty.
    inline InteractionCandidate candidateOf(EntityID target, const InteractableComponent &interactable,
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
    inline void Update(Registry &registry, const SpatialIndex &index, EntityID player, EventBus &events,
                       const PlayerControlComponent &control)
    {
        if (!control.interactRequested)
            return;

        auto *pos = registry.get<PositionComponent>(player);
        auto *playerCollision = registry.get<CollisionComponent>(player);
        if (!pos || !playerCollision)
        {
            LOG_TRACE("InteractionSystem: missing pos or collision component on player");
            return;
        }

        constexpr float kInteractMargin = 8.f; // px of "reach" beyond actual box contact

        AABB playerBox = playerCollision->resolve(pos->x, pos->y);
        AABB reachBox{
            playerBox.x - kInteractMargin,
            playerBox.y - kInteractMargin,
            playerBox.width + kInteractMargin * 2.f,
            playerBox.height + kInteractMargin * 2.f};
        const float px = playerBox.x + playerBox.width / 2.f;
        const float py = playerBox.y + playerBox.height / 2.f;

        // The index reports entities in ascending id order, so a stable sort
        // by distance keeps the lower id first on a tie.
        std::vector<std::pair<float, EntityID>> inReach;
        index.query(reachBox, [&](EntityID candidate)
        {
            const auto *interactable = registry.get<InteractableComponent>(candidate);
            if (candidate == player || !interactable)
                return false;
            const auto *cPos = registry.get<PositionComponent>(candidate);
            const auto *cCollision = registry.get<CollisionComponent>(candidate);
            if (!cPos || !cCollision)
                return false; // an Interactable with no collision box can't be reached this way

            const AABB box = cCollision->resolve(cPos->x, cPos->y);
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
    // enters the box of an interactable with a Touch option (the enter rule
    // of TriggerContact, per option: a player who arrived inside one must
    // leave it first). Of several entered in one step, the lowest entity id
    // wins, and of its options the first. A request while a script runs is
    // dropped by the director, as a press is; the player has to leave and
    // come back.
    inline void UpdateTouch(Registry &registry, EntityID player, EventBus &events)
    {
        const std::optional<AABB> playerBox = TriggerContacts::boxOf(registry, player);
        if (!playerBox)
            return;

        EntityID hit = NullEntity;
        std::size_t hitOption = 0;
        // Reads and writes components only, so iterating with each is safe.
        registry.each<InteractableComponent>([&](EntityID id, InteractableComponent &interactable)
        {
            if (id == player)
                return;
            const std::optional<AABB> box = TriggerContacts::boxOf(registry, id);
            if (!box)
                return; // a trigger without a box never fires
            const bool overlapping = playerBox->intersects(*box);
            std::optional<std::size_t> entered;
            for (std::size_t i = 0; i < interactable.options.size(); ++i)
            {
                InteractableComponent::Option &option = interactable.options[i];
                if (option.trigger == InteractableComponent::Trigger::Touch &&
                    TriggerContacts::enter(option.contact, overlapping) && !entered)
                    entered = i;
            }
            if (entered && (hit == NullEntity || id.index < hit.index ||
                            (id.index == hit.index && id.generation < hit.generation)))
            {
                hit = id;
                hitOption = *entered;
            }
        });
        if (hit == NullEntity)
            return;
        const auto &interactable = *registry.get<InteractableComponent>(hit);
        const InteractableComponent::Option &option = interactable.options[hitOption];
        LOG_DEBUG("InteractionSystem: touched -> " + option.interactionId);
        events.publish(InteractionRequested{player, {candidateOf(hit, interactable, option)}});
    }
}
