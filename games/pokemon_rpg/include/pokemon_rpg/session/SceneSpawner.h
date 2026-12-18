#pragma once

namespace engine { class PrefabLibrary; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
struct Scene;

// Creates the entities of a scene.
namespace SceneSpawner
{
    // In file order. `prefabs` must be the library the scene was parsed with.
    // An interactable gets the targetKey "<scene id>/<entity id>", the same
    // every time the scene loads, so one-shot interactions stay completed (D44).
    // Once every entity exists, each swarm gets its creatures' ids, they get a
    // SwarmMemberComponent, and it gathers around its leader, or around its own
    // position without one (docs/12_swarm, D118). A team's leader gets its field.
    void spawnEntities(const Scene &scene, engine::Registry &registry, const engine::PrefabLibrary &prefabs);
}

} // namespace pokemon_rpg
