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
    void spawnEntities(const Scene &scene, engine::Registry &registry, const engine::PrefabLibrary &prefabs);
}

} // namespace pokemon_rpg
