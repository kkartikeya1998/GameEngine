#include "game/ecs/GameComponents.h"
#include <format>
#include <unordered_set>
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "game/content/metadata/InteractionAssetMetadata.h"
#include "game/content/metadata/ItemMetadata.h"
#include "game/core/Random.h"
#include "game/ecs/health/HealthComponent.h"
#include "game/ecs/interaction/InteractableComponent.h"
#include "game/ecs/interaction/WarpComponent.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "game/ecs/inventory/InventoryComponent.h"
#include "game/ecs/movement/FreeMovementComponent.h"
#include "game/ecs/movement/MovementCapabilityComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"
#include "game/ecs/npc/TileRestrictionComponent.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/npc/WildSpawnComponent.h"
#include "game/ecs/player/PlayerControlComponent.h"

namespace
{
    // A box the player walks into needs a collider that lets them in.
    void checkTriggerBox(ComponentCheck &check)
    {
        check.requireComponent("collider", "needs a \"collider\" for the player to walk into");
        if (const ColliderDef *collider = check.def<ColliderDef>(); collider && collider->solid)
            check.error("needs a collider with \"solid\": false, or the player can't walk into it");
    }

    // What every moving entity has, whoever decides where it goes.
    void addMotion(SpawnContext &ctx)
    {
        ctx.ensure<VelocityComponent>();
        ctx.ensure<MovementStateComponent>();
        ctx.add<DirectionComponent>(Direction::DOWN);
    }

    MovementDef parseMovement(JsonReader &in)
    {
        MovementDef def;
        def.speed = in.required<float>("speed");
        def.sprintMultiplier = in.optional("sprintMultiplier", def.sprintMultiplier);
        return def;
    }

    void checkMovement(const MovementDef &def, ComponentCheck &check)
    {
        if (!(def.speed > 0.f))
            check.errorAt("speed", "must be > 0");
        if (!(def.sprintMultiplier > 0.f))
            check.errorAt("sprintMultiplier", "must be > 0");
    }

    void spawnMovement(const MovementDef &def, SpawnContext &ctx)
    {
        addMotion(ctx);
        ctx.add<FreeMovementComponent>(def.speed, def.sprintMultiplier);
    }

    TraversalDef parseTraversal(JsonReader &in)
    {
        TraversalDef def;
        const auto modes = in.required<std::vector<std::string>>("modes");
        const bool readable = in.ok(); // else an element may stand for one already reported
        for (std::size_t i = 0; i < modes.size(); ++i)
        {
            if (modes[i] == "walking")
                def.modes = def.modes | Traversal::Walking;
            else if (modes[i] == "surfing")
                def.modes = def.modes | Traversal::Surfing;
            else if (modes[i] == "flying")
                def.modes = def.modes | Traversal::Flying;
            else if (readable)
                in.error(std::format("modes[{}]", i),
                         std::format("expected one of \"walking\", \"surfing\", \"flying\", got \"{}\"", modes[i]));
        }
        return def;
    }

    void checkTraversal(const TraversalDef &def, ComponentCheck &check)
    {
        if (!any(def.modes))
            check.errorAt("modes", "needs at least one mode");
    }

    void spawnTraversal(const TraversalDef &def, SpawnContext &ctx)
    {
        ctx.add<MovementCapabilityComponent>(def.modes);
    }

    WanderDef parseWander(JsonReader &in)
    {
        WanderDef def;
        def.speed = in.required<float>("speed");
        def.allowedTiles = in.optional("allowedTiles", def.allowedTiles);
        return def;
    }

    void checkWander(const WanderDef &def, ComponentCheck &check)
    {
        if (!(def.speed > 0.f))
            check.errorAt("speed", "must be > 0");
        for (std::size_t i = 0; i < def.allowedTiles.size(); ++i)
            if (def.allowedTiles[i].x < 0 || def.allowedTiles[i].y < 0)
                check.errorAt(std::format("allowedTiles[{}]", i), "a tile can't be negative");
    }

    void spawnWander(const WanderDef &def, SpawnContext &ctx)
    {
        addMotion(ctx);
        ctx.add<WanderAIComponent>().wanderSpeed = def.speed;
        if (def.allowedTiles.empty())
            return;
        std::unordered_set<TileCoord, TileCoordHash> tiles;
        for (const Vec2i tile : def.allowedTiles)
            tiles.insert(TileCoord{tile.x, tile.y});
        ctx.add<TileRestrictionComponent>(std::move(tiles));
    }

    CreatureDef parseCreature(JsonReader &in)
    {
        CreatureDef def;
        def.species = in.required<int>("species");
        def.level = in.range("level", def.level);
        return def;
    }

    void checkCreature(const CreatureDef &def, ComponentCheck &check)
    {
        if (def.species < 1)
            check.errorAt("species", "must be >= 1");
        if (def.level.min < 1)
            check.errorAt("level", "must be >= 1");
    }

    HealthDef parseHealth(JsonReader &in)
    {
        return HealthDef{in.required<int>("max")};
    }

    void checkHealth(const HealthDef &def, ComponentCheck &check)
    {
        if (def.max < 1)
            check.errorAt("max", "must be >= 1");
    }

    void spawnHealth(const HealthDef &def, SpawnContext &ctx)
    {
        ctx.add<HealthComponent>(def.max, def.max);
    }

    InteractableDef parseInteractable(JsonReader &in)
    {
        InteractableDef def;
        def.interaction = in.required<std::string>("interaction");
        def.trigger = in.oneOf<InteractableDef::Trigger>(
            "trigger", {{"press", InteractableDef::Trigger::Press}, {"touch", InteractableDef::Trigger::Touch}},
            def.trigger);
        return def;
    }

    void checkInteractable(const InteractableDef &def, ComponentCheck &check)
    {
        check.require<InteractionAssetMetadata>("interaction", def.interaction);
        // InteractionSystem finds its target by the collider.
        if (def.trigger == InteractableDef::Trigger::Touch)
            checkTriggerBox(check);
        else
            check.requireComponent("collider", "needs a \"collider\" for the player to reach");
    }

    void spawnInteractable(const InteractableDef &def, SpawnContext &ctx)
    {
        ctx.add<InteractableComponent>(def.interaction, def.trigger);
    }

    WorldItemDef parseWorldItem(JsonReader &in)
    {
        WorldItemDef def;
        def.item = in.required<std::string>("item");
        def.quantity = in.optional("quantity", def.quantity);
        return def;
    }

    void checkWorldItem(const WorldItemDef &def, ComponentCheck &check)
    {
        check.require<ItemMetadata>("item", def.item);
        if (def.quantity < 1)
            check.errorAt("quantity", "must be >= 1");
    }

    WarpDef parseWarp(JsonReader &in)
    {
        WarpDef def;
        def.scene = in.required<std::string>("scene");
        def.spawn = in.optional("spawn", def.spawn);
        return def;
    }

    void checkWarp(const WarpDef &def, ComponentCheck &check)
    {
        if (def.scene.empty())
            check.errorAt("scene", "must not be empty");
        if (def.spawn.empty())
            check.errorAt("spawn", "must not be empty");
        checkTriggerBox(check);
    }

    void spawnWarp(const WarpDef &def, SpawnContext &ctx)
    {
        ctx.add<WarpComponent>(def.scene, def.spawn);
    }

    void spawnWorldItem(const WorldItemDef &def, SpawnContext &ctx)
    {
        ctx.add<WorldItemComponent>(def.item, def.quantity);
    }
}

void registerGameComponents(ComponentRegistry &components, Random &random)
{
    components.add<MovementDef>("movement", parseMovement, checkMovement, spawnMovement);
    components.add<TraversalDef>("traversal", parseTraversal, checkTraversal, spawnTraversal);
    components.add<WanderDef>("wander", parseWander, checkWander, spawnWander);
    components.add<CreatureDef>("creature", parseCreature, checkCreature,
                                [&random](const CreatureDef &def, SpawnContext &ctx)
                                {
                                    ctx.add<WildSpawnComponent>(def.species,
                                                                random.range(def.level.min, def.level.max));
                                });
    components.add<HealthDef>("health", parseHealth, checkHealth, spawnHealth);
    components.add<InventoryDef>(
        "inventory", [](JsonReader &) { return InventoryDef{}; }, [](const InventoryDef &, ComponentCheck &) {},
        [](const InventoryDef &, SpawnContext &ctx) { ctx.add<InventoryComponent>(); });
    components.add<PlayerControlDef>(
        "playerControl", [](JsonReader &) { return PlayerControlDef{}; },
        [](const PlayerControlDef &, ComponentCheck &) {},
        [](const PlayerControlDef &, SpawnContext &ctx) { ctx.add<PlayerControlComponent>(); });
    components.add<InteractableDef>("interactable", parseInteractable, checkInteractable, spawnInteractable);
    components.add<WorldItemDef>("worldItem", parseWorldItem, checkWorldItem, spawnWorldItem);
    components.add<WarpDef>("warp", parseWarp, checkWarp, spawnWarp);
}
