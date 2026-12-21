#include "pokemon_rpg/ecs/GameComponents.h"
#include <algorithm>
#include <format>
#include <optional>
#include <unordered_set>
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/InteractionAssetMetadata.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureStats.h"
#include "pokemon_rpg/ecs/battle/HealthBarAnchorComponent.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"
#include "pokemon_rpg/ecs/battle/StatsComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/interaction/WarpComponent.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/ecs/inventory/InventoryComponent.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "pokemon_rpg/ecs/movement/FreeMovementComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"
#include "pokemon_rpg/ecs/movement/MovementStateComponent.h"
#include "pokemon_rpg/ecs/npc/NpcComponent.h"
#include "pokemon_rpg/ecs/npc/SwarmComponent.h"
#include "pokemon_rpg/ecs/npc/TileRestrictionComponent.h"
#include "pokemon_rpg/ecs/npc/WanderAIComponent.h"
#include "pokemon_rpg/ecs/player/PlayerControlComponent.h"

namespace pokemon_rpg
{
using engine::AssetHandle;
using engine::ColliderDef;
using engine::ComponentCheck;
using engine::ComponentRegistry;
using engine::Direction;
using engine::DirectionComponent;
using engine::JsonReader;
using engine::Random;
using engine::SpawnContext;
using engine::Vec2i;
using engine::VelocityComponent;

namespace
{
    // A box the player walks into needs a collider that lets them in.
    void checkTriggerBox(ComponentCheck &check)
    {
        check.requireComponent("collider", "needs a \"collider\" for the player to walk into");
        if (const ColliderDef *collider = check.def<ColliderDef>(); collider && collider->solid)
            check.error("needs a collider with \"solid\": false, or the player can't walk into it");
    }

    // What every moving entity has, whoever decides where it goes: the
    // intent is what MovementSystem moves it by (D94), on foot (D109).
    void addMotion(SpawnContext &ctx)
    {
        ctx.ensure<VelocityComponent>();
        ctx.ensure<MovementStateComponent>();
        ctx.add<DirectionComponent>(Direction::DOWN);
        ctx.add<ActorIntentComponent>();
        const LocomotionDef walker;
        const LocomotionDef &locomotion = ctx.def<LocomotionDef>() ? *ctx.def<LocomotionDef>() : walker;
        ctx.add<LocomotionComponent>(modeOf(locomotion.mode), locomotion.modes);
    }

    // "onFoot" or "flying"; anything else is reported at `key`.
    std::optional<LocomotionKind> kindNamed(JsonReader &in, const std::string &key, const std::string &name)
    {
        if (name == "onFoot")
            return LocomotionKind::OnFoot;
        if (name == "flying")
            return LocomotionKind::Flying;
        in.error(key, std::format("expected \"onFoot\" or \"flying\", got \"{}\"", name));
        return std::nullopt;
    }

    LocomotionDef parseLocomotion(JsonReader &in)
    {
        LocomotionDef def;
        const std::string mode = in.required<std::string>("mode");
        if (!in.ok())
            return def; // reported: no mode to check the list against
        if (const auto kind = kindNamed(in, "mode", mode))
            def.mode = *kind;
        def.modes = LocomotionKinds{def.mode};
        if (!in.contains("modes"))
            return def;
        const auto modes = in.required<std::vector<std::string>>("modes");
        if (!in.ok())
            return def; // the list itself was reported
        LocomotionKinds kinds;
        bool named = true; // else the missing mode may be the one reported
        for (std::size_t i = 0; i < modes.size(); ++i)
        {
            if (const auto kind = kindNamed(in, std::format("modes[{}]", i), modes[i]))
                kinds.add(*kind);
            else
                named = false;
        }
        def.modeListed = !named || kinds.has(def.mode);
        def.modes = kinds;
        def.modes.add(def.mode);
        return def;
    }

    void checkLocomotion(const LocomotionDef &def, ComponentCheck &check)
    {
        if (!def.modeListed)
            check.errorAt("modes", "must include its \"mode\"");
        if (!check.def<MovementDef>() && !check.def<WanderDef>())
            check.error("needs \"movement\" or \"wander\": only a mover has a locomotion");
    }

    MovementDef parseMovement(JsonReader &in)
    {
        MovementDef def;
        if (in.contains("speed"))
            def.speed = in.required<float>("speed");
        if (in.contains("sprintMultiplier"))
            def.sprintMultiplier = in.required<float>("sprintMultiplier");
        return def;
    }

    void checkMovement(const MovementDef &def, ComponentCheck &check)
    {
        if (def.speed && !(*def.speed > 0.f))
            check.errorAt("speed", "must be > 0");
        if (def.sprintMultiplier && !(*def.sprintMultiplier > 0.f))
            check.errorAt("sprintMultiplier", "must be > 0");
    }

    void spawnMovement(const MovementDef &def, SpawnContext &ctx, const MovementConfig &config)
    {
        addMotion(ctx);
        const float speed = ctx.def<PlayerControlDef>() ? config.playerSpeed : config.npcSpeed;
        ctx.add<FreeMovementComponent>(def.speed.value_or(speed), def.sprintMultiplier.value_or(config.sprintMultiplier));
    }

    WanderDef parseWander(JsonReader &in)
    {
        WanderDef def;
        if (in.contains("speed"))
            def.speed = in.required<float>("speed");
        def.allowedTiles = in.optional("allowedTiles", def.allowedTiles);
        return def;
    }

    void checkWander(const WanderDef &def, ComponentCheck &check)
    {
        if (def.speed && !(*def.speed > 0.f))
            check.errorAt("speed", "must be > 0");
        for (std::size_t i = 0; i < def.allowedTiles.size(); ++i)
            if (def.allowedTiles[i].x < 0 || def.allowedTiles[i].y < 0)
                check.errorAt(std::format("allowedTiles[{}]", i), "a tile can't be negative");
        if (check.def<MovementDef>())
            check.error("can't be combined with \"movement\": both set the entity's speed (D97)");
    }

    void spawnWander(const WanderDef &def, SpawnContext &ctx, const MovementConfig &config)
    {
        addMotion(ctx);
        ctx.add<WanderAIComponent>();
        ctx.add<FreeMovementComponent>(def.speed.value_or(config.npcSpeed), 1.f); // no sprint (D97)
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
        def.species = in.required<std::string>("species");
        def.level = in.range("level", def.level);
        if (in.contains("moves"))
            def.moves = in.required<std::vector<std::string>>("moves");
        if (in.contains("slotWeights"))
            def.slotWeights = in.numbers<int>("slotWeights", 1, kMaxMoves);
        return def;
    }

    // A list of moves at `key` that replaces a species' own.
    void checkMoves(const std::vector<std::string> &moves, const std::string &key, ComponentCheck &check)
    {
        if (moves.empty() || moves.size() > kMaxMoves)
            check.errorAt(key, std::format("needs 1 to {} moves (got {})", kMaxMoves, moves.size()));
        for (std::size_t i = 0; i < moves.size(); ++i)
            (void)check.require<MoveMetadata>(std::format("{}[{}]", key, i), moves[i]); // reported there if unknown
    }

    // The odds at `key` of `moves`, or else of the moves of `species` (null: unknown, reported).
    void checkSlotWeights(const std::vector<int> &weights, const std::optional<std::vector<std::string>> &moves,
                          const Species *species, const std::string &key, ComponentCheck &check)
    {
        if (!std::ranges::all_of(weights, [](int weight) { return weight >= 1; }))
            check.errorAt(key, "each must be >= 1");
        if (!moves && !species)
            return;
        const std::size_t count = moves ? moves->size() : species->moves.size();
        if (weights.size() != count)
            check.errorAt(key, std::format("needs one per move, {} (got {})", count, weights.size()));
    }

    void checkCreature(const CreatureDef &def, ComponentCheck &check)
    {
        const Species *species = check.require<Species>("species", def.species); // reported there if unknown
        if (def.level.min < 1)
            check.errorAt("level", "must be >= 1");
        if (def.moves) // else the species' moves, checked with the species
            checkMoves(*def.moves, "moves", check);
        if (def.slotWeights)
            checkSlotWeights(*def.slotWeights, def.moves, species, "slotWeights", check);
    }

    void spawnCreature(const CreatureDef &def, SpawnContext &ctx, Random &random)
    {
        // The check found the species, and the database is immutable since.
        const AssetHandle<Species> handle = ctx.assets().handle<Species>(def.species);
        const Species &species = ctx.assets().get(handle);
        const int level = random.range(def.level.min, def.level.max);
        const CreatureStatValues stats = CreatureStats::at(species.base, level);

        ctx.add<CreatureComponent>(handle, level);
        ctx.add<ElevationComponent>(); // every creature can leave the ground (D83), grounded at z 0
        ctx.add<ActionComponent>();    // and can use a move (D94): Ready
        ctx.add<ExperienceComponent>(Experience::at(species.growth, level));
        StatsComponent &battleStats =
            ctx.add<StatsComponent>(stats.attack, stats.defense, stats.spAttack, stats.spDefense, stats.speed);
        for (std::size_t i = 0; i < species.types.size() && i < battleStats.types.size(); ++i)
            battleStats.types[i] = ctx.assets().handle<TypeInfo>(species.types[i]);
        MovesetComponent &moveset = ctx.add<MovesetComponent>();
        // Both lists were checked: 1–4 moves that exist.
        for (const std::string &move : def.moves ? *def.moves : species.moves)
            if (moveset.count < moveset.slots.size())
                moveset.slots[moveset.count++] = ctx.assets().handle<MoveMetadata>(move);
        if (def.slotWeights) // checked: one per move
            std::ranges::copy(*def.slotWeights, moveset.weights.emplace().begin());

        if (!ctx.def<HealthDef>()) // else "health" sets the max
            ctx.add<HealthComponent>(stats.maxHP, stats.maxHP);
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

    HealthBarDef parseHealthBar(JsonReader &in)
    {
        return HealthBarDef{in.required<float>("offset")};
    }

    void checkHealthBar(const HealthBarDef &def, ComponentCheck &check)
    {
        if (def.offset < 0.f)
            check.errorAt("offset", "must be >= 0");
        check.requireComponent("sprite", "needs a \"sprite\": the offset is in its image pixels");
    }

    void spawnHealthBar(const HealthBarDef &def, SpawnContext &ctx)
    {
        ctx.add<HealthBarAnchorComponent>(def.offset);
    }

    // "interaction", "trigger" and "radius" of one option, or of the shorthand.
    InteractableDef::Option parseInteractableOption(JsonReader &in)
    {
        InteractableDef::Option option;
        option.interaction = in.required<std::string>("interaction");
        option.trigger = in.oneOf<InteractableDef::Trigger>("trigger",
                                                            {{"press", InteractableDef::Trigger::Press},
                                                             {"touch", InteractableDef::Trigger::Touch},
                                                             {"proximity", InteractableDef::Trigger::Proximity}},
                                                            option.trigger);
        if (option.trigger == InteractableDef::Trigger::Proximity)
            option.radius = in.required<float>("radius");
        else if (in.contains("radius"))
        {
            (void)in.optional("radius", 0.f); // marks it as known: one error for it, not two
            in.error("radius", "is only for a \"proximity\" trigger");
        }
        return option;
    }

    InteractableDef parseInteractable(JsonReader &in)
    {
        InteractableDef def;
        def.name = in.optional("name", std::string());
        if (!in.contains("options"))
        {
            def.options.push_back(parseInteractableOption(in));
            return def;
        }
        def.shorthand = false;
        for (const char *key : {"interaction", "trigger"})
            if (in.contains(key))
            {
                (void)in.optional(key, std::string()); // marks it as known: one error for it, not two
                in.error(key, "belongs in an option when there are \"options\"");
            }
        in.forEachObject("options",
                         [&](JsonReader &entry)
                         {
                             InteractableDef::Option option = parseInteractableOption(entry);
                             option.label = entry.optional("label", std::string());
                             entry.finish();
                             def.options.push_back(std::move(option));
                         });
        if (in.ok() && def.options.empty())
            in.error("options", "needs at least one option");
        return def;
    }

    void checkInteractable(const InteractableDef &def, ComponentCheck &check)
    {
        bool touch = false;
        bool reached = false; // press or proximity: any collider
        for (std::size_t i = 0; i < def.options.size(); ++i)
        {
            const InteractableDef::Option &option = def.options[i];
            const std::string prefix = def.shorthand ? "" : std::format("options[{}].", i);
            (void)check.require<InteractionAssetMetadata>(prefix + "interaction",
                                                          option.interaction); // reported there if unknown
            if (option.trigger == InteractableDef::Trigger::Proximity && !(option.radius > 0.f))
                check.errorAt(prefix + "radius", std::format("must be > 0 (got {})", option.radius));
            (option.trigger == InteractableDef::Trigger::Touch ? touch : reached) = true;
        }
        // InteractionSystem finds its target by the collider.
        if (touch)
            checkTriggerBox(check);
        else if (reached)
            check.requireComponent("collider", "needs a \"collider\" for the player to reach");
    }

    void spawnInteractable(const InteractableDef &def, SpawnContext &ctx)
    {
        InteractableComponent &interactable = ctx.add<InteractableComponent>();
        interactable.name = def.name;
        const float tile = static_cast<float>(ctx.assets().tileSize());
        for (const InteractableDef::Option &option : def.options)
            interactable.options.push_back({option.interaction, option.label, option.trigger, {}, option.radius * tile});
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

    SwarmDef parseSwarm(JsonReader &in)
    {
        SwarmDef def;
        if (in.contains("leader"))
            def.leader = in.required<std::string>("leader");
        def.members = in.required<std::vector<std::string>>("members");
        def.roam = in.vec2("roam");
        def.spread = in.optional("spread", def.spread);
        def.spacing = in.optional("spacing", def.spacing);
        if (in.contains("battle"))
        {
            JsonReader battle = in.child("battle");
            def.battle = SwarmDef::Battle{battle.required<int>("atOnce")};
            battle.finish();
        }
        return def;
    }

    void checkSwarm(const SwarmDef &def, ComponentCheck &check)
    {
        const std::size_t count = def.members.size() + (def.leader ? 1 : 0);
        if (count < 2)
            check.errorAt("members", std::format("a swarm needs at least 2 creatures, its leader included (got {})", count));
        if (!(def.roam.x > 0.f) || !(def.roam.y > 0.f))
            check.errorAt("roam", "both must be > 0");
        if (!(def.spread > 0.f))
            check.errorAt("spread", "must be > 0");
        if (!(def.spacing > 0.f))
            check.errorAt("spacing", "must be > 0");
        else if (def.spread > 0.f && def.spacing > def.spread)
            check.errorAt("spacing", "must not be above \"spread\"");
        if (def.battle && def.battle->atOnce < 1)
            check.errorAt("battle.atOnce", "must be >= 1");
    }

    void spawnSwarm(const SwarmDef &def, SpawnContext &ctx)
    {
        const float tile = static_cast<float>(ctx.assets().tileSize());
        auto &swarm = ctx.add<SwarmComponent>();
        swarm.spread = def.spread * tile;
        swarm.spacing = def.spacing * tile;
        swarm.roam = def.roam * tile;
        if (def.battle)
            swarm.fightAtOnce = static_cast<std::size_t>(def.battle->atOnce); // >= 1, checked
    }

    TeamDef parseTeam(JsonReader &in)
    {
        TeamDef def;
        def.field = in.required<std::string>("field");
        in.forEachObject("members",
                         [&](JsonReader &entry)
                         {
                             TeamDef::Member member;
                             member.species = entry.required<std::string>("species");
                             member.level = entry.required<int>("level");
                             if (entry.contains("moves"))
                                 member.moves = entry.required<std::vector<std::string>>("moves");
                             if (entry.contains("slotWeights"))
                                 member.slotWeights = entry.numbers<int>("slotWeights", 1, kMaxMoves);
                             entry.finish();
                             def.members.push_back(std::move(member));
                         });
        return def;
    }

    void checkTeam(const TeamDef &def, ComponentCheck &check)
    {
        check.requireComponent("creature", "needs a \"creature\": the leader fights first");
        if (check.def<WildDef>())
            check.error("can't be \"wild\": a wild one is gone once it is beaten");
        check.requireComponent("interactable", "needs an \"interactable\" whose script starts the battle");
        check.requireComponent("movement", "needs \"movement\", not \"wander\": the leader stands in its place and "
                                           "walks only in the battle");
        if (def.members.empty())
            check.errorAt("members", "needs at least 1, besides the leader");
        for (std::size_t i = 0; i < def.members.size(); ++i)
        {
            const TeamDef::Member &member = def.members[i];
            const std::string at = std::format("members[{}].", i);
            const Species *species = check.require<Species>(at + "species", member.species); // reported there if unknown
            if (member.level < 1 || member.level > Experience::kMaxLevel)
                check.errorAt(at + "level",
                              std::format("must be from 1 to {} (got {})", Experience::kMaxLevel, member.level));
            if (member.moves)
                checkMoves(*member.moves, at + "moves", check);
            if (member.slotWeights)
                checkSlotWeights(*member.slotWeights, member.moves, species, at + "slotWeights", check);
        }
    }
}

void registerGameComponents(ComponentRegistry &components, Random &random, const MovementConfig &movement)
{
    components.add<MovementDef>("movement", parseMovement, checkMovement,
                                [movement](const MovementDef &def, SpawnContext &ctx) { spawnMovement(def, ctx, movement); });
    components.add<WanderDef>("wander", parseWander, checkWander,
                              [movement](const WanderDef &def, SpawnContext &ctx) { spawnWander(def, ctx, movement); });
    components.add<LocomotionDef>("locomotion", parseLocomotion, checkLocomotion,
                                  [](const LocomotionDef &, SpawnContext &) {}); // read by addMotion
    components.add<CreatureDef>("creature", parseCreature, checkCreature,
                                [&random](const CreatureDef &def, SpawnContext &ctx) { spawnCreature(def, ctx, random); });
    components.add<WildDef>(
        "wild", [](JsonReader &) { return WildDef{}; }, [](const WildDef &, ComponentCheck &) {},
        [](const WildDef &, SpawnContext &ctx) { ctx.add<WildComponent>(); });
    components.add<NpcDef>(
        "npc", [](JsonReader &) { return NpcDef{}; }, [](const NpcDef &, ComponentCheck &) {},
        [](const NpcDef &, SpawnContext &ctx) { ctx.add<NpcComponent>(); });
    components.add<HealthDef>("health", parseHealth, checkHealth, spawnHealth);
    components.add<HealthBarDef>("healthBar", parseHealthBar, checkHealthBar, spawnHealthBar);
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
    components.add<SwarmDef>("swarm", parseSwarm, checkSwarm, spawnSwarm);
    components.add<TeamDef>("team", parseTeam, checkTeam,
                            [](const TeamDef &, SpawnContext &ctx) { ctx.add<TeamComponent>(); });
}

} // namespace pokemon_rpg
