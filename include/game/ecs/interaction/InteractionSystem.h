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

        for (EntityID candidate : registry.view<InteractableComponent, PositionComponent>())
        {
            if (candidate.index == player.index && candidate.generation == player.generation)
                continue; // safety guard, shouldn't normally trigger

            auto *cPos = registry.get<PositionComponent>(candidate);
            auto *cCollision = registry.get<CollisionComponent>(candidate);
            if (!cPos || !cCollision)
                continue; // an Interactable with no collision box can't be reached this way

            AABB candidateBox = cCollision->resolve(cPos->x, cPos->y);
            if (reachBox.intersects(candidateBox))
            {
                auto *interactable = registry.get<InteractableComponent>(candidate);
                events.publish(
                    InteractionRequested{player, candidate, interactable->interactionId, interactable->targetKey});
                LOG_INFO("InteractionSystem: HIT -> " + interactable->interactionId);
                return; // first overlap wins
            }
        }
    }
}
