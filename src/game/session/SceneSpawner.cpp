#include "game/session/SceneSpawner.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/session/Scene.h"

void SceneSpawner::spawnEntities(const Scene &scene, Registry &registry, const PrefabLibrary &prefabs)
{
    for (const Scene::Entity &placed : scene.entities)
    {
        const EntityID entity = prefabs.spawn(registry, placed.components, placed.position);
        if (auto *interactable = registry.get<InteractableComponent>(entity))
            interactable->targetKey = scene.id + "/" + placed.id; // the parser requires an id here
    }
}
