#include "pokemon_rpg/session/SceneSpawner.h"
#include <cstddef>
#include <string>
#include <vector>
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "engine/utility/Assert.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/session/Scene.h"

namespace pokemon_rpg
{
using engine::EntityID;
using engine::PrefabLibrary;
using engine::Registry;

namespace
{
    // Ties the swarm placed as scene.entities[index] to its creatures.
    // `spawned` holds the entity of each placement, in the same order.
    void joinSwarm(const Scene &scene, const SwarmDef &def, std::size_t index, const std::vector<EntityID> &spawned,
                   Registry &registry)
    {
        const EntityID swarmId = spawned[index];
        const auto join = [&](const std::string &id)
        {
            std::size_t i = 0;
            while (i < scene.entities.size() && scene.entities[i].id != id)
                ++i;
            ENGINE_ASSERT(i < scene.entities.size()); // SceneParser checked it
            registry.add<SwarmMemberComponent>(spawned[i], swarmId);
            return i;
        };

        SwarmComponent &swarm = *registry.get<SwarmComponent>(swarmId); // join adds to another pool
        swarm.focus = scene.entities[index].position;
        if (def.leader)
        {
            const std::size_t leader = join(*def.leader);
            swarm.leader = spawned[leader];
            swarm.focus = scene.entities[leader].position;
        }
        for (const std::string &member : def.members)
            swarm.members.push_back(spawned[join(member)]);
    }
}

void SceneSpawner::spawnEntities(const Scene &scene, Registry &registry, const PrefabLibrary &prefabs)
{
    std::vector<EntityID> spawned;
    spawned.reserve(scene.entities.size());
    for (const Scene::Entity &placed : scene.entities)
    {
        const EntityID entity = prefabs.spawn(registry, placed.components, placed.position);
        if (auto *interactable = registry.get<InteractableComponent>(entity))
            interactable->targetKey = scene.id + "/" + placed.id; // the parser requires an id here
        spawned.push_back(entity);
    }
    for (std::size_t i = 0; i < scene.entities.size(); ++i)
    {
        if (const SwarmDef *swarm = scene.entities[i].components.find<SwarmDef>())
            joinSwarm(scene, *swarm, i, spawned, registry);
        if (const TeamDef *team = scene.entities[i].components.find<TeamDef>())
            registry.get<TeamComponent>(spawned[i])->field = scene.areas.at(team->field); // SceneParser checked it
    }
}

} // namespace pokemon_rpg
