#pragma once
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
    // Starts the interactions of the press trigger (the default).
    // Free-movement world: no tile grid, so "interactable" means the
    // player's collision box (inflated by a small margin) overlaps the
    // candidate's collision box — not a facing-direction point check.
    // Of several, the nearest wins: the smallest distance between box
    // centres, ties to the lower entity id (S29, D39). Candidates come from
    // the spatial index; overlap is checked against their current components.
    inline void Update(Registry &registry, const SpatialIndex &index, EntityID player, EventBus &events,
                       const PlayerControlComponent &control)
    {
        if (!control.interactRequested)
            return;

        LOG_INFO("InteractionSystem: E pressed, checking for target");

        auto *pos = registry.get<PositionComponent>(player);
        auto *playerCollision = registry.get<CollisionComponent>(player);
        if (!pos || !playerCollision)
        {
            LOG_INFO("InteractionSystem: missing pos or collision component on player");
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

        // The index reports candidates in ascending id order, so a strict
        // "closer than" keeps the lower id on a tie. Published after the
        // query: handlers may change the registry.
        EntityID hit = NullEntity;
        float best = 0.f;
        index.query(reachBox, [&](EntityID candidate)
        {
            const auto *candidateInteractable = registry.get<InteractableComponent>(candidate);
            if (candidate == player || !candidateInteractable ||
                candidateInteractable->trigger != InteractableComponent::Trigger::Press)
                return false; // a Touch trigger is started by walking in, not by the key
            const auto *cPos = registry.get<PositionComponent>(candidate);
            const auto *cCollision = registry.get<CollisionComponent>(candidate);
            if (!cPos || !cCollision)
                return false; // an Interactable with no collision box can't be reached this way

            const AABB box = cCollision->resolve(cPos->x, cPos->y);
            if (!reachBox.intersects(box))
                return false;
            const float dx = box.x + box.width / 2.f - px;
            const float dy = box.y + box.height / 2.f - py;
            const float distSq = dx * dx + dy * dy;
            if (hit == NullEntity || distSq < best)
            {
                hit = candidate;
                best = distSq;
            }
            return false;
        });

        if (hit != NullEntity)
        {
            const auto *interactable = registry.get<InteractableComponent>(hit);
            events.publish(InteractionRequested{player, hit, interactable->interactionId, interactable->targetKey});
            LOG_INFO("InteractionSystem: HIT -> " + interactable->interactionId);
        }
    }

    // Publishes InteractionRequested when the player's box enters the box of
    // a Touch interactable (the enter rule of TriggerContact: a player who
    // arrived inside one must leave it first). Of several entered in one
    // step, the lowest entity id wins. A request while a script runs is
    // dropped by the director, as a press is; the player has to leave and
    // come back.
    inline void UpdateTouch(Registry &registry, EntityID player, EventBus &events)
    {
        const EntityID hit = TriggerContacts::update<InteractableComponent>(
            registry, player, [](InteractableComponent &interactable)
            { return interactable.trigger == InteractableComponent::Trigger::Touch ? &interactable.contact : nullptr; });
        if (hit == NullEntity)
            return;
        const auto *interactable = registry.get<InteractableComponent>(hit);
        LOG_DEBUG("InteractionSystem: touched -> " + interactable->interactionId);
        events.publish(InteractionRequested{player, hit, interactable->interactionId, interactable->targetKey});
    }
}
