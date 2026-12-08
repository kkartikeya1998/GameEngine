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

namespace InteractionSystem
{
    // Free-movement world: no tile grid, so "interactable" means the
    // player's collision box (inflated by a small margin) overlaps the
    // candidate's collision box — not a facing-direction point check.
    inline void Update(Registry &registry, EntityID player, EventBus &events, const PlayerControlComponent &control)
    {
        if (!control.interactRequested)
            return;

        LOG_INFO("InteractionSystem: E pressed, checking for target");

        auto *pos = registry.get<PositionComponent>(player);
        auto *playerCollision = registry.get<CollisionComponent>(player);
        if (!pos || !playerCollision)
        {
            LOG_INFO("InteractionSystem: missing pos or dir component on player");
            return;
        }

        // LOG_INFO("InteractionSystem: player at (" + std::to_string(pos->x) + "," + std::to_string(pos->y) +
        //          ") facing " + std::to_string(static_cast<int>(dir->facing)));

        constexpr float kInteractMargin = 8.f; // px of "reach" beyond actual box contact

        AABB playerBox = playerCollision->resolve(pos->x, pos->y);
        AABB reachBox{
            playerBox.x - kInteractMargin,
            playerBox.y - kInteractMargin,
            playerBox.width + kInteractMargin * 2.f,
            playerBox.height + kInteractMargin * 2.f};

        // First overlap wins. Published after the loop: handlers may change the registry.
        EntityID hit = NullEntity;
        registry.each<InteractableComponent, PositionComponent>(
            [&](EntityID candidate, const InteractableComponent &, const PositionComponent &cPos)
        {
            if (hit != NullEntity)
                return;
            if (candidate == player)
                return; // safety guard, shouldn't normally trigger

            const auto *cCollision = registry.get<CollisionComponent>(candidate);
            if (!cCollision)
                return; // an Interactable with no collision box can't be reached this way

            if (reachBox.intersects(cCollision->resolve(cPos.x, cPos.y)))
                hit = candidate;
        });

        if (hit != NullEntity)
        {
            const auto *interactable = registry.get<InteractableComponent>(hit);
            events.publish(InteractionRequested{player, hit, interactable->interactionId, interactable->targetKey});
            LOG_INFO("InteractionSystem: HIT -> " + interactable->interactionId);
        }
    }
}
