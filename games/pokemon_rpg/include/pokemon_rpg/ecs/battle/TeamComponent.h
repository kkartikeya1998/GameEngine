#pragma once

#include "engine/math/Rect.h"

namespace pokemon_rpg
{
// On a Pokemon that leads a team (the "team" component, docs/14_trainer_battle,
// D156, D157): a battle with it is one with its team, in its field. The
// members aren't in the world until then: SessionContent::teams has what they
// are made from, by the leader's InteractableComponent::targetKey.
struct TeamComponent
{
    engine::FloatRect field; // world px; written by SceneSpawner, from the area the team names
};

} // namespace pokemon_rpg
