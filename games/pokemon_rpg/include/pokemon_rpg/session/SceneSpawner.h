#pragma once

class PrefabLibrary;
class Registry;
struct Scene;

// Creates the entities of a scene.
namespace SceneSpawner
{
    // In file order. `prefabs` must be the library the scene was parsed with.
    // An interactable gets the targetKey "<scene id>/<entity id>", the same
    // every time the scene loads, so one-shot interactions stay completed (D44).
    void spawnEntities(const Scene &scene, Registry &registry, const PrefabLibrary &prefabs);
}
