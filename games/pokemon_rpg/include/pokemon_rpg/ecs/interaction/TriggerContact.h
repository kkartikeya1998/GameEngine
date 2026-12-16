#pragma once
#include <optional>
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/AABB.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// TriggerContact — the enter rule of a box the player walks into (a warp, a
// touch or proximity option): it fires when the player's box starts to overlap it,
// once, and again only after the player has left it.
//
// A trigger starts unarmed and is armed the first step the player is seen
// outside it. A player who arrives on a trigger (a scene was entered, so every
// trigger is new) therefore has to leave it first. Runtime state: part of the
// trigger's ECS component, never of a file.
// ---------------------------------------------------------------------------
struct TriggerContact
{
    bool armed = false; // the player was outside the box since it last fired
};

namespace TriggerContacts
{
    // Updates `contact` for one step. True if the player entered the box: it
    // overlaps now, and the trigger was armed. The trigger is disarmed then,
    // whether or not the caller acts on it.
    inline bool enter(TriggerContact &contact, bool overlapping)
    {
        if (!overlapping)
        {
            contact.armed = true;
            return false;
        }
        const bool entered = contact.armed;
        contact.armed = false;
        return entered;
    }

    // The entity's collision box in the world, if it has one.
    inline std::optional<engine::AABB> boxOf(const engine::Registry &registry, engine::EntityID id)
    {
        const auto *pos = registry.get<engine::PositionComponent>(id);
        const auto *collision = registry.get<engine::CollisionComponent>(id);
        if (!pos || !collision)
            return std::nullopt;
        return collision->resolve(pos->x, pos->y);
    }

    // Updates the contact of every T whose `contactOf(T &)` isn't null (T's
    // without one aren't triggers) against the player's box, and returns the
    // lowest id of those the player entered this step, or NullEntity. Nothing
    // changes if the player has no box. A trigger without a box never fires.
    // Reads and writes components only, so iterating with each is safe.
    template <typename T, typename ContactOf>
    engine::EntityID update(engine::Registry &registry, engine::EntityID player, ContactOf contactOf)
    {
        const std::optional<engine::AABB> playerBox = boxOf(registry, player);
        if (!playerBox)
            return engine::NullEntity;

        engine::EntityID first = engine::NullEntity;
        registry.each<T>([&](engine::EntityID id, T &component)
        {
            TriggerContact *contact = contactOf(component);
            if (!contact || id == player)
                return;
            const std::optional<engine::AABB> box = boxOf(registry, id);
            if (!box || !enter(*contact, playerBox->intersects(*box)))
                return;
            if (first == engine::NullEntity || id.index < first.index ||
                (id.index == first.index && id.generation < first.generation))
                first = id;
        });
        return first;
    }
}

} // namespace pokemon_rpg
