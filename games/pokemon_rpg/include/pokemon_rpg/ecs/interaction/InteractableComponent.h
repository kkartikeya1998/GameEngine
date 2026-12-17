#pragma once
#include <string>
#include <utility>
#include <vector>
#include "pokemon_rpg/ecs/interaction/TriggerContact.h"

namespace pokemon_rpg
{
// What the entity offers the player: one or more interactions, each with its
// own trigger (docs/04_assets/FORMAT.md §8.2, D53). Press options in reach are
// offered together (InteractionSystem::update); with two or more the director
// lets the player pick.
struct InteractableComponent {
    enum class Trigger
    {
        Press, // the interact key, in reach (InteractionSystem::update)
        Touch,    // the player walks into the box (InteractionSystem::updateTouch)
        Proximity // the player comes within `radius` of the box (InteractionSystem::updateProximity)
    };

    struct Option
    {
        std::string interactionId;
        std::string label; // the menu text after the name; empty = the interaction id
        Trigger trigger = Trigger::Press;
        TriggerContact contact; // runtime: the enter rule of a Touch or Proximity trigger
        float radius = 0.f;     // world px around the box, for Proximity
    };

    std::string name; // the menu text before each label; empty = none
    std::vector<Option> options; // in file order; at least one from a file
    // Which placement this is, e.g. "route_1/bulbasaur_1" (SceneSpawner): the
    // same every time the scene loads, so one-shot interactions stay completed
    // (InteractionFlags, D44). Empty = not placed by a scene: not tracked.
    std::string targetKey;

    InteractableComponent() = default;
    // One option without a label: the file's shorthand.
    explicit InteractableComponent(std::string interactionId, Trigger trigger = Trigger::Press)
        : options{Option{std::move(interactionId), {}, trigger, {}}}
    {
    }
};

} // namespace pokemon_rpg
