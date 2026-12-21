// Tests for the game's components (pokemon_rpg/ecs/GameComponents.h): what each one
// adds, its defaults and what its check rejects. Items and interactions come
// from fixtures/scripts/, types, moves and species from fixtures/creatures/.
#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "TestAssets.h"
#include "engine/ecs/ComponentRegistry.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/VelocityComponent.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"
#include "pokemon_rpg/ecs/actor/ActorIntentComponent.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"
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
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::ComponentDefs;
using engine::ComponentRegistry;
using engine::Direction;
using engine::DirectionComponent;
using engine::EntityID;
using engine::Random;
using engine::registerEngineComponents;
using engine::Registry;
using engine::VelocityComponent;

namespace
{
    using Errors = std::vector<std::string>;
    using nlohmann::json;

    // The components of a team's leader with this "team", and more of them if given.
    std::string leaderOf(const std::string &team, const std::string &more = "")
    {
        return R"({"collider": {"size": [1, 1], "unit": "tiles"}, "creature": {"species": "bulbasaur"},
                   "interactable": {"interaction": "giftPotion"}, "movement": {"speed": 60}, )" +
               more + "\"team\": " + team + "}";
    }

    struct Fixture
    {
        Fixture() : assets(TestAssets::makeAssets({"scripts", "creatures"}))
        {
            registerEngineComponents(components);
            registerGameComponents(components, random);
        }

        ComponentDefs parse(const char *text) const
        {
            auto defs = components.parse(json::parse(text), "components", *assets);
            const std::string first = defs.ok() ? "" : defs.error().front();
            REQUIRE_MESSAGE(defs.ok(), first);
            return std::move(defs.value());
        }

        EntityID spawn(const ComponentDefs &defs)
        {
            const EntityID entity = registry.create();
            components.spawn(defs, registry, entity, *assets);
            return entity;
        }

        EntityID spawn(const char *text) { return spawn(parse(text)); }

        Errors errors(const char *text) const
        {
            const auto defs = components.parse(json::parse(text), "components", *assets);
            return defs.ok() ? Errors{} : defs.error();
        }

        void checkAtRest(EntityID e) const
        {
            const auto *velocity = registry.get<VelocityComponent>(e);
            REQUIRE(velocity != nullptr);
            CHECK(velocity->vx == 0.f);
            CHECK(velocity->vy == 0.f);
            const auto *direction = registry.get<DirectionComponent>(e);
            REQUIRE(direction != nullptr);
            CHECK(direction->facing == Direction::DOWN);
            const auto *state = registry.get<MovementStateComponent>(e);
            REQUIRE(state != nullptr);
            CHECK(state->current == MovementState::Idle);
        }

        std::unique_ptr<AssetDatabase> assets;
        Random random{7};
        ComponentRegistry components;
        Registry registry;
    };
}

TEST_SUITE("GameComponents")
{
    TEST_CASE("movement adds free movement and what moving needs")
    {
        Fixture f;
        const EntityID e = f.spawn(R"({"movement": {"speed": 90, "sprintMultiplier": 2}})");
        const auto *movement = f.registry.get<FreeMovementComponent>(e);
        REQUIRE(movement != nullptr);
        CHECK(movement->speed == 90.f);
        CHECK(movement->sprintMultiplier == 2.f);
        f.checkAtRest(e);
        const auto *intent = f.registry.get<ActorIntentComponent>(e); // what it is moved by (D94)
        REQUIRE(intent != nullptr);
        CHECK(intent->move == engine::Vec2f{0.f, 0.f});
        CHECK_FALSE(intent->sprint);
        CHECK_FALSE(intent->jump);

        const EntityID byDefault = f.spawn(R"({"movement": {"speed": 90}})");
        CHECK(f.registry.get<FreeMovementComponent>(byDefault)->sprintMultiplier == 1.5f);
    }

    TEST_CASE("a mover that says no speed gets game.json's: the player's own, everyone else the npcs'")
    {
        Fixture f;
        ComponentRegistry tuned;
        registerEngineComponents(tuned);
        registerGameComponents(tuned, f.random, MovementConfig{200.f, 40.f, 3.f});
        const auto spawned = [&](const char *text)
        {
            const auto defs = tuned.parse(json::parse(text), "components", *f.assets);
            REQUIRE(defs.ok());
            const EntityID entity = f.registry.create();
            tuned.spawn(defs.value(), f.registry, entity, *f.assets);
            return *f.registry.get<FreeMovementComponent>(entity);
        };
        const FreeMovementComponent player = spawned(R"({"movement": {}, "playerControl": {}})");
        CHECK(player.speed == 200.f);
        CHECK(player.sprintMultiplier == 3.f);
        CHECK(spawned(R"({"movement": {}})").speed == 40.f);
        const FreeMovementComponent wanderer = spawned(R"({"wander": {}})");
        CHECK(wanderer.speed == 40.f);
        CHECK(wanderer.sprintMultiplier == 1.f); // it never sprints (D97)
        CHECK(spawned(R"({"wander": {"speed": 75}})").speed == 75.f); // its own comes first
    }

    TEST_CASE("every mover is on foot: movement and wander add a LocomotionComponent (D109)")
    {
        Fixture f;
        for (const char *text : {R"({"movement": {"speed": 90}})", R"({"wander": {"speed": 60}})"})
        {
            CAPTURE(text);
            const EntityID mover = f.spawn(text);
            const auto *locomotion = f.registry.get<LocomotionComponent>(mover);
            REQUIRE(locomotion != nullptr);
            CHECK(std::holds_alternative<OnFoot>(locomotion->mode));
        }
        CHECK_FALSE(f.registry.has<LocomotionComponent>(f.spawn(R"({"wild": {}})"))); // not a mover
    }

    TEST_CASE("wander adds the AI, its intent, its speed (no sprint), and a tile restriction only when tiles are given")
    {
        Fixture f;
        const EntityID anywhere = f.spawn(R"({"wander": {"speed": 60}})");
        REQUIRE(f.registry.has<WanderAIComponent>(anywhere));
        REQUIRE(f.registry.has<ActorIntentComponent>(anywhere));
        const auto *speed = f.registry.get<FreeMovementComponent>(anywhere); // D97
        REQUIRE(speed != nullptr);
        CHECK(speed->speed == 60.f);
        CHECK(speed->sprintMultiplier == 1.f);
        CHECK_FALSE(f.registry.has<TileRestrictionComponent>(anywhere));
        f.checkAtRest(anywhere);

        const EntityID fenced = f.spawn(R"({"wander": {"speed": 60, "allowedTiles": [[2, 3], [3, 3]]}})");
        const auto *restriction = f.registry.get<TileRestrictionComponent>(fenced);
        REQUIRE(restriction != nullptr);
        CHECK(restriction->allowedTiles.size() == 2);
        CHECK(restriction->isAllowed(2, 3));
        CHECK(restriction->isAllowed(3, 3));
        CHECK_FALSE(restriction->isAllowed(3, 2));
    }

    TEST_CASE("creature rolls a level in its range at every spawn")
    {
        Fixture f;
        const ComponentDefs defs = f.parse(R"({"creature": {"species": "charmander", "level": [3, 5]}})");
        const AssetHandle<Species> charmander = f.assets->handle<Species>("charmander");
        std::vector<int> seen(6, 0);
        for (int i = 0; i < 200; ++i)
        {
            const CreatureComponent creature = *f.registry.get<CreatureComponent>(f.spawn(defs));
            CHECK(creature.species == charmander);
            REQUIRE(creature.level >= 3);
            REQUIRE(creature.level <= 5);
            ++seen[static_cast<std::size_t>(creature.level)];
        }
        CHECK(seen[3] > 0);
        CHECK(seen[4] > 0);
        CHECK(seen[5] > 0);

        const EntityID byDefault = f.spawn(R"({"creature": {"species": "bulbasaur"}})");
        CHECK(f.registry.get<CreatureComponent>(byDefault)->level == 5);
    }

    TEST_CASE("creature starts with the exp of the start of its level on its species' curve")
    {
        Fixture f;
        const EntityID id = f.spawn(R"({"creature": {"species": "bulbasaur", "level": [7, 7]}})");
        const auto *experience = f.registry.get<ExperienceComponent>(id);
        REQUIRE(experience != nullptr);
        CHECK(experience->exp == Experience::at(Growth::MediumFast, 7)); // the fixture's bulbasaur
        CHECK(experience->exp == 343);
    }

    TEST_CASE("creature adds an elevation, grounded at z 0 - nothing else does")
    {
        Fixture f;
        const EntityID creature = f.spawn(R"({"creature": {"species": "bulbasaur"}})");
        const auto *elevation = f.registry.get<ElevationComponent>(creature);
        REQUIRE(elevation != nullptr);
        CHECK(elevation->grounded());
        CHECK(elevation->z == 0.f);
        CHECK(elevation->jumpBuffer == 0.f);
        CHECK(elevation->recovery == 0.f);

        CHECK_FALSE(f.registry.has<ElevationComponent>(f.spawn(R"({"movement": {"speed": 100}})")));
    }

    TEST_CASE("creature adds a Ready action (D94) - nothing else does")
    {
        Fixture f;
        const auto *action = f.registry.get<ActionComponent>(f.spawn(R"({"creature": {"species": "bulbasaur"}})"));
        REQUIRE(action != nullptr);
        CHECK(std::holds_alternative<Ready>(action->state));

        CHECK_FALSE(f.registry.has<ActionComponent>(f.spawn(R"({"movement": {"speed": 100}})")));
    }

    TEST_CASE("creature adds its stats at the level, and full health with the max HP of those stats")
    {
        Fixture f;
        const EntityID e = f.spawn(R"({"creature": {"species": "bulbasaur", "level": [10, 10]}})");
        const auto *stats = f.registry.get<StatsComponent>(e);
        REQUIRE(stats != nullptr);
        CHECK(stats->attack == 14); // base 49 at level 10: 2*49*10/100 + 5
        CHECK(stats->defense == 14);
        CHECK(stats->spAttack == 18);
        CHECK(stats->spDefense == 18);
        CHECK(stats->speed == 14);
        CHECK(stats->types[0] == f.assets->handle<TypeInfo>("grass"));
        CHECK_FALSE(stats->types[1].valid());
        const auto *health = f.registry.get<HealthComponent>(e);
        REQUIRE(health != nullptr);
        CHECK(health->maxHP == 29); // base 45 at level 10: 2*45*10/100 + 10 + 10
        CHECK(health->currentHP == 29);
        CHECK_FALSE(f.registry.has<WildComponent>(e));

        const EntityID twoTypes = f.spawn(R"({"creature": {"species": "charmander"}})");
        CHECK(f.registry.get<StatsComponent>(twoTypes)->types[1] == f.assets->handle<TypeInfo>("normal"));
    }

    TEST_CASE("health on a creature replaces the max HP of its stats, in any order")
    {
        Fixture f;
        const EntityID after = f.spawn(R"({"creature": {"species": "bulbasaur"}, "health": {"max": 100}})");
        CHECK(f.registry.get<HealthComponent>(after)->maxHP == 100);
        CHECK(f.registry.get<HealthComponent>(after)->currentHP == 100);
        const EntityID before = f.spawn(R"({"health": {"max": 7}, "creature": {"species": "bulbasaur"}})");
        CHECK(f.registry.get<HealthComponent>(before)->maxHP == 7);
    }

    TEST_CASE("creature knows its species' moves, in slot order, and the rest of the slots are empty")
    {
        Fixture f;
        const auto tackle = f.assets->handle<MoveMetadata>("tackle");
        const auto ember = f.assets->handle<MoveMetadata>("ember");

        const auto *one = f.registry.get<MovesetComponent>(f.spawn(R"({"creature": {"species": "bulbasaur"}})"));
        REQUIRE(one != nullptr);
        CHECK(one->count == 1);
        CHECK(one->slots[0] == tackle);
        CHECK_FALSE(one->slots[1].valid());
        CHECK_FALSE(one->slots[3].valid());

        const auto *two = f.registry.get<MovesetComponent>(f.spawn(R"({"creature": {"species": "charmander"}})"));
        REQUIRE(two != nullptr);
        CHECK(two->count == 2);
        CHECK(two->slots[0] == tackle);
        CHECK(two->slots[1] == ember);
        CHECK_FALSE(two->slots[2].valid());
    }

    TEST_CASE("creature.moves replaces the species' moves")
    {
        Fixture f;
        const auto tackle = f.assets->handle<MoveMetadata>("tackle");
        const auto ember = f.assets->handle<MoveMetadata>("ember");

        const auto *swapped = f.registry.get<MovesetComponent>(
            f.spawn(R"({"creature": {"species": "charmander", "moves": ["ember"]}})"));
        REQUIRE(swapped != nullptr);
        CHECK(swapped->count == 1);
        CHECK(swapped->slots[0] == ember);
        CHECK_FALSE(swapped->slots[1].valid());

        const auto *four = f.registry.get<MovesetComponent>(
            f.spawn(R"({"creature": {"species": "bulbasaur", "moves": ["ember", "tackle", "ember", "tackle"]}})"));
        REQUIRE(four != nullptr);
        CHECK(four->count == 4);
        CHECK(four->slots[0] == ember);
        CHECK(four->slots[3] == tackle);
    }

    TEST_CASE("creature.slotWeights are kept for its slots - without them it has none of its own (D175)")
    {
        Fixture f;
        const auto *own = f.registry.get<MovesetComponent>(f.spawn(
            R"({"creature": {"species": "bulbasaur", "moves": ["ember", "tackle"], "slotWeights": [20, 80]}})"));
        REQUIRE(own != nullptr);
        REQUIRE(own->weights.has_value());
        CHECK(*own->weights == std::array{20, 80, 0, 0});
        CHECK_FALSE(f.registry.get<MovesetComponent>(f.spawn(R"({"creature": {"species": "bulbasaur"}})"))->weights.has_value());

        CHECK(f.errors(R"({"creature": {"species": "bulbasaur", "moves": ["ember", "tackle"], "slotWeights": [20]}})") ==
              Errors{"components.creature.slotWeights: needs one per move, 2 (got 1)"});
        CHECK(f.errors(R"({"creature": {"species": "bulbasaur", "moves": ["ember", "tackle"], "slotWeights": [0, 5]}})") ==
              Errors{"components.creature.slotWeights: each must be >= 1"});
    }

    TEST_CASE("wild marks a wild creature")
    {
        Fixture f;
        CHECK(f.registry.has<WildComponent>(f.spawn(R"({"creature": {"species": "bulbasaur"}, "wild": {}})")));
        CHECK(f.errors(R"({"wild": {"tame": false}})") == Errors{"components.wild.tame: unknown key"});
    }

    TEST_CASE("npc marks a character, and needs nothing else (D148)")
    {
        Fixture f;
        CHECK(f.registry.has<NpcComponent>(f.spawn(R"({"npc": {}})")));
        CHECK_FALSE(f.registry.has<NpcComponent>(f.spawn(R"({"creature": {"species": "bulbasaur"}, "wild": {}})")));
        CHECK(f.errors(R"({"npc": {"name": "Fox"}})") == Errors{"components.npc.name: unknown key"});
    }

    TEST_CASE("healthBar anchors the bar its offset in image px above the position, and needs a sprite")
    {
        Fixture f;
        f.assets = TestAssets::makeAssets({"scenes"}); // its "props" sheet
        const EntityID e = f.spawn(R"({"sprite": {"sheet": "props", "frame": "sign"}, "healthBar": {"offset": 36}})");
        const auto *anchor = f.registry.get<HealthBarAnchorComponent>(e);
        REQUIRE(anchor != nullptr);
        CHECK(anchor->offset == 36.f); // image px: HealthBarRenderer applies the sprite's scale

        CHECK(f.errors(R"({"healthBar": {"offset": 36}})") ==
              Errors{"components.healthBar: needs a \"sprite\": the offset is in its image pixels"});
        CHECK(f.errors(R"({"sprite": {"sheet": "props", "frame": "sign"}, "healthBar": {"offset": -1}})") ==
              Errors{"components.healthBar.offset: must be >= 0"});
        CHECK(f.errors(R"({"sprite": {"sheet": "props", "frame": "sign"}, "healthBar": {}})") ==
              Errors{"components.healthBar.offset: required key is missing"});
    }

    TEST_CASE("health starts full, inventory empty, playerControl idle")
    {
        Fixture f;
        const EntityID e = f.spawn(R"({"health": {"max": 35}, "inventory": {}, "playerControl": {}})");
        const auto *health = f.registry.get<HealthComponent>(e);
        REQUIRE(health != nullptr);
        CHECK(health->currentHP == 35);
        CHECK(health->maxHP == 35);
        REQUIRE(f.registry.has<InventoryComponent>(e));
        CHECK(f.registry.get<InventoryComponent>(e)->items.empty());
        CHECK(f.registry.has<PlayerControlComponent>(e)); // a marker: the input comes through the intent
    }

    TEST_CASE("interactable names an interaction and leaves the target key to the placement")
    {
        Fixture f;
        const EntityID e = f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles"},
            "interactable": {"interaction": "giftPotion", "trigger": "press"}
        })");
        const auto *interactable = f.registry.get<InteractableComponent>(e);
        REQUIRE(interactable != nullptr);
        REQUIRE(interactable->options.size() == 1);
        CHECK(interactable->options[0].interactionId == "giftPotion");
        CHECK(interactable->options[0].label.empty());
        CHECK(interactable->name.empty());
        CHECK(interactable->targetKey.empty());
        CHECK(interactable->options[0].trigger == InteractableComponent::Trigger::Press);
    }

    TEST_CASE("interactable options keep their order, labels and triggers, under one name")
    {
        Fixture f;
        const EntityID e = f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles", "solid": false},
            "interactable": {"name": "Bulbasaur", "options": [
                {"label": "Battle", "interaction": "battleThenGift"},
                {"interaction": "giftPotion", "trigger": "press"},
                {"label": "Ambush", "interaction": "dialogueThenGift", "trigger": "touch"}]}
        })");
        const auto *interactable = f.registry.get<InteractableComponent>(e);
        REQUIRE(interactable != nullptr);
        CHECK(interactable->name == "Bulbasaur");
        REQUIRE(interactable->options.size() == 3);
        CHECK(interactable->options[0].interactionId == "battleThenGift");
        CHECK(interactable->options[0].label == "Battle");
        CHECK(interactable->options[0].trigger == InteractableComponent::Trigger::Press);
        CHECK(interactable->options[1].interactionId == "giftPotion");
        CHECK(interactable->options[1].label.empty());
        CHECK(interactable->options[2].trigger == InteractableComponent::Trigger::Touch);
        CHECK_FALSE(interactable->options[2].contact.armed);

        const auto *named = f.registry.get<InteractableComponent>(f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles"},
            "interactable": {"name": "Sign", "interaction": "giftPotion"}
        })"));
        REQUIRE(named != nullptr);
        CHECK(named->name == "Sign"); // the shorthand may have a name too
        REQUIRE(named->options.size() == 1);
    }

    TEST_CASE("a touch interactable starts unarmed, so a player already inside it must leave first")
    {
        Fixture f;
        const EntityID e = f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles", "solid": false},
            "interactable": {"interaction": "giftPotion", "trigger": "touch"}
        })");
        const auto *interactable = f.registry.get<InteractableComponent>(e);
        REQUIRE(interactable != nullptr);
        REQUIRE(interactable->options.size() == 1);
        CHECK(interactable->options[0].trigger == InteractableComponent::Trigger::Touch);
        CHECK_FALSE(interactable->options[0].contact.armed);
    }

    TEST_CASE("warp holds its scene and spawn, \"default\" unless one is given")
    {
        Fixture f;
        const EntityID named = f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles", "solid": false},
            "warp": {"scene": "forest", "spawn": "gate"}
        })");
        const auto *warp = f.registry.get<WarpComponent>(named);
        REQUIRE(warp != nullptr);
        CHECK(warp->sceneId == "forest");
        CHECK(warp->spawn == "gate");
        CHECK_FALSE(warp->contact.armed);

        const EntityID unnamed = f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles", "solid": false},
            "warp": {"scene": "forest"}
        })");
        CHECK(f.registry.get<WarpComponent>(unnamed)->spawn == "default");
    }

    TEST_CASE("a warp needs a scene and a collider that isn't solid")
    {
        Fixture f;
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles", "solid": false}, "warp": {}})") ==
              Errors{"components.warp.scene: required key is missing"});
        CHECK(f.errors(R"({"warp": {"scene": "forest"}})") ==
              Errors{"components.warp: needs a \"collider\" for the player to walk into"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"}, "warp": {"scene": "forest"}})") ==
              Errors{"components.warp: needs a collider with \"solid\": false, or the player can't walk into it"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles", "solid": false},
                           "warp": {"scene": "", "spawn": ""}})") ==
              Errors{"components.warp.scene: must not be empty", "components.warp.spawn: must not be empty"});
    }

    TEST_CASE("a touch interactable needs a collider that isn't solid, a press one may block")
    {
        Fixture f;
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion", "trigger": "touch"}})") ==
              Errors{"components.interactable: needs a collider with \"solid\": false, or the player can't walk into it"});
        CHECK(f.errors(R"({"interactable": {"interaction": "giftPotion", "trigger": "touch"}})") ==
              Errors{"components.interactable: needs a \"collider\" for the player to walk into"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion"}})")
                  .empty());
    }

    TEST_CASE("worldItem holds one of its item unless a quantity is given")
    {
        Fixture f;
        const EntityID one = f.spawn(R"({"worldItem": {"item": "potion"}})");
        const auto *item = f.registry.get<WorldItemComponent>(one);
        REQUIRE(item != nullptr);
        CHECK(item->itemId == "potion");
        CHECK(item->quantity == 1);
        const EntityID three = f.spawn(R"({"worldItem": {"item": "ball", "quantity": 3}})");
        CHECK(f.registry.get<WorldItemComponent>(three)->quantity == 3);
    }

    TEST_CASE("swarm holds its distances in world px and leaves its ids to the scene (D118)")
    {
        Fixture f;
        const float tile = static_cast<float>(f.assets->tileSize());
        const ComponentDefs defs = f.parse(R"({"swarm": {"leader": "a", "members": ["b", "c"], "roam": [2.5, 0.75]}})");
        const auto *def = defs.find<SwarmDef>();
        REQUIRE(def != nullptr);
        CHECK(def->leader == "a");
        CHECK(def->members == std::vector<std::string>{"b", "c"});

        const auto *swarm = f.registry.get<SwarmComponent>(f.spawn(defs));
        REQUIRE(swarm != nullptr);
        CHECK(swarm->roam.x == doctest::Approx(2.5f * tile));
        CHECK(swarm->roam.y == doctest::Approx(0.75f * tile));
        CHECK(swarm->spread == doctest::Approx(tile)); // the defaults (D122)
        CHECK(swarm->spacing == doctest::Approx(0.6f * tile));
        CHECK(swarm->leader == engine::NullEntity);
        CHECK(swarm->members.empty());

        const ComponentDefs leaderless =
            f.parse(R"({"swarm": {"members": ["b", "c"], "roam": [1, 1], "spread": 2, "spacing": 0.5}})");
        CHECK_FALSE(leaderless.find<SwarmDef>()->leader.has_value());
        const auto *loose = f.registry.get<SwarmComponent>(f.spawn(leaderless));
        CHECK(loose->spread == doctest::Approx(2.f * tile));
        CHECK(loose->spacing == doctest::Approx(0.5f * tile));
    }

    TEST_CASE("swarm.battle says how many fight at a time - without it they fight one by one (D132)")
    {
        Fixture f;
        const auto *alone = f.registry.get<SwarmComponent>(f.spawn(R"({"swarm": {"members": ["a", "b"], "roam": [1, 1]}})"));
        REQUIRE(alone != nullptr);
        CHECK_FALSE(alone->fightAtOnce.has_value());

        const auto *together = f.registry.get<SwarmComponent>(
            f.spawn(R"({"swarm": {"members": ["a", "b"], "roam": [1, 1], "battle": {"atOnce": 3}}})"));
        REQUIRE(together != nullptr);
        CHECK(together->fightAtOnce == 3);

        CHECK(f.errors(R"({"swarm": {"members": ["a", "b"], "roam": [1, 1], "battle": {"atOnce": 0}}})") ==
              Errors{"components.swarm.battle.atOnce: must be >= 1"});
        CHECK(f.errors(R"({"swarm": {"members": ["a", "b"], "roam": [1, 1], "battle": {}}})") ==
              Errors{"components.swarm.battle.atOnce: required key is missing"});
        CHECK(f.errors(R"({"swarm": {"members": ["a", "b"], "roam": [1, 1], "battle": {"atOnce": 1, "all": true}}})") ==
              Errors{"components.swarm.battle.all: unknown key"});
    }

    TEST_CASE("a swarm needs two creatures, a territory and distances that fit")
    {
        Fixture f;
        CHECK(f.errors(R"({"swarm": {}})") == Errors{"components.swarm.members: required key is missing",
                                                     "components.swarm.roam: required key is missing"});
        CHECK(f.errors(R"({"swarm": {"members": ["b"], "roam": [1, 1]}})") ==
              Errors{"components.swarm.members: a swarm needs at least 2 creatures, its leader included (got 1)"});
        CHECK(f.errors(R"({"swarm": {"leader": "a", "members": ["b"], "roam": [1, 1]}})") == Errors{});
        CHECK(f.errors(R"({"swarm": {"members": ["a", "b"], "roam": [1, 0], "spread": 0, "spacing": -1}})") ==
              Errors{"components.swarm.roam: both must be > 0", "components.swarm.spread: must be > 0",
                     "components.swarm.spacing: must be > 0"});
        CHECK(f.errors(R"({"swarm": {"members": ["a", "b"], "roam": [1, 1], "spread": 0.5}})") ==
              Errors{"components.swarm.spacing: must not be above \"spread\""});
    }

    TEST_CASE("team names a field and its members, and leaves the field's place to the scene (D157)")
    {
        Fixture f;
        const ComponentDefs defs = f.parse(leaderOf(R"({"field": "pond", "members": [
            {"species": "charmander", "level": 5}, {"species": "bulbasaur", "level": 100, "moves": ["ember"], "slotWeights": [7]}]})").c_str());
        const auto *def = defs.find<TeamDef>();
        REQUIRE(def != nullptr);
        CHECK(def->field == "pond");
        REQUIRE(def->members.size() == 2);
        CHECK(def->members[0].species == "charmander");
        CHECK(def->members[0].level == 5);
        CHECK_FALSE(def->members[0].moves.has_value());
        CHECK(def->members[1].species == "bulbasaur");
        CHECK(def->members[1].level == 100);
        REQUIRE(def->members[1].moves.has_value());
        CHECK(*def->members[1].moves == std::vector<std::string>{"ember"});
        CHECK(def->members[1].slotWeights == std::vector{7});
        CHECK_FALSE(def->members[0].slotWeights.has_value());

        const auto *team = f.registry.get<TeamComponent>(f.spawn(defs));
        REQUIRE(team != nullptr);
        CHECK((team->field == engine::FloatRect{}));
    }

    TEST_CASE("a team's leader is a creature with a script that walks only in the battle, and isn't wild")
    {
        Fixture f;
        CHECK(f.errors(R"({"team": {"field": "pond", "members": [{"species": "bulbasaur", "level": 5}]}})") ==
              Errors{"components.team: needs a \"creature\": the leader fights first",
                     "components.team: needs an \"interactable\" whose script starts the battle",
                     "components.team: needs \"movement\", not \"wander\": the leader stands in its place and walks "
                     "only in the battle"});
        const char *team = R"({"field": "pond", "members": [{"species": "bulbasaur", "level": 5}]})";
        CHECK(f.errors(leaderOf(team).c_str()) == Errors{});
        CHECK(f.errors(leaderOf(team, R"("wild": {}, )").c_str()) ==
              Errors{"components.team: can't be \"wild\": a wild one is gone once it is beaten"});
    }

    TEST_CASE("a team's bad values are reported at their keys")
    {
        Fixture f;
        CHECK(f.errors(leaderOf("{}").c_str()) == Errors{"components.team.field: required key is missing",
                                                         "components.team.members: required key is missing"});
        // "atOnce" comes with the first team that needs it (D158).
        CHECK(f.errors(leaderOf(R"({"field": "pond", "members": [], "atOnce": 2})").c_str()) ==
              Errors{"components.team.atOnce: unknown key"});
        CHECK(f.errors(leaderOf(R"({"field": "pond", "members": []})").c_str()) ==
              Errors{"components.team.members: needs at least 1, besides the leader"});
        CHECK(f.errors(leaderOf(R"({"field": "pond", "members": [
                  {"species": "bulbasaur", "wild": true}, {"species": "bulbasaur", "level": [3, 5]}]})").c_str()) ==
              Errors{"components.team.members[0].level: required key is missing",
                     "components.team.members[0].wild: unknown key",
                     "components.team.members[1].level: expected an integer, got an array of 2"});
        CHECK(f.errors(leaderOf(R"({"field": "pond", "members": [
                  {"species": "missingno", "level": 0}, {"species": "bulbasaur", "level": 101, "moves": []},
                  {"species": "bulbasaur", "level": 5, "moves": ["tackle", "splash"], "slotWeights": [1]}]})").c_str()) ==
              Errors{"components.team.members[0].species: unknown Species 'missingno'",
                     "components.team.members[0].level: must be from 1 to 100 (got 0)",
                     "components.team.members[1].level: must be from 1 to 100 (got 101)",
                     "components.team.members[1].moves: needs 1 to 4 moves (got 0)",
                     "components.team.members[2].moves[1]: unknown Move 'splash'",
                     "components.team.members[2].slotWeights: needs one per move, 2 (got 1)"});
    }

    TEST_CASE("bad values are reported at their key")
    {
        Fixture f;
        CHECK(f.errors(R"({"movement": {"speed": 0, "sprintMultiplier": -1}})") ==
              Errors{"components.movement.speed: must be > 0",
                     "components.movement.sprintMultiplier: must be > 0"});
        CHECK(f.errors(R"({"wander": {"speed": -5, "allowedTiles": [[0, 0], [1, -1]]}})") ==
              Errors{"components.wander.speed: must be > 0",
                     "components.wander.allowedTiles[1]: a tile can't be negative"});
        CHECK(f.errors(R"({"movement": {"speed": 90}, "wander": {"speed": 60}})") ==
              Errors{"components.wander: can't be combined with \"movement\": both set the entity's speed (D97)"});
        CHECK(f.errors(R"({"creature": {"species": "missingno", "level": [0, 3]}})") ==
              Errors{"components.creature.species: unknown Species 'missingno'",
                     "components.creature.level: must be >= 1"});
        CHECK(f.errors(R"({"creature": {"species": 1}})") ==
              Errors{"components.creature.species: expected a string, got 1"});
        CHECK(f.errors(R"({"creature": {"species": "bulbasaur", "level": [7, 3]}})") ==
              Errors{"components.creature.level: min is above max"});
        CHECK(f.errors(R"({"creature": {"species": "bulbasaur", "moves": []}})") ==
              Errors{"components.creature.moves: needs 1 to 4 moves (got 0)"});
        CHECK(f.errors(R"({"creature": {"species": "bulbasaur",
                                        "moves": ["tackle", "ember", "tackle", "ember", "tackle"]}})") ==
              Errors{"components.creature.moves: needs 1 to 4 moves (got 5)"});
        CHECK(f.errors(R"({"creature": {"species": "bulbasaur", "moves": ["tackle", "splash"]}})") ==
              Errors{"components.creature.moves[1]: unknown Move 'splash'"});
        CHECK(f.errors(R"({"creature": {"species": "bulbasaur", "moves": "tackle"}})") ==
              Errors{"components.creature.moves: expected an array, got \"tackle\""});
        CHECK(f.errors(R"({"health": {"max": 0}})") == Errors{"components.health.max: must be >= 1"});
        CHECK(f.errors(R"({"worldItem": {"item": "potion", "quantity": 0}})") ==
              Errors{"components.worldItem.quantity: must be >= 1"});
        CHECK(f.errors(R"({"inventory": {"items": []}})") == Errors{"components.inventory.items: unknown key"});
    }

    TEST_CASE("locomotion sets a mover's start mode and the modes it may enter (D110)")
    {
        Fixture f;
        const EntityID flyer = f.spawn(R"({"wander": {"speed": 60}, "locomotion": {"mode": "flying"}})");
        const auto *locomotion = f.registry.get<LocomotionComponent>(flyer);
        REQUIRE(locomotion != nullptr);
        CHECK(std::holds_alternative<Flying>(locomotion->mode));
        CHECK(locomotion->modes == LocomotionKinds{LocomotionKind::Flying}); // just its mode

        const EntityID both = f.spawn(
            R"({"movement": {"speed": 90}, "locomotion": {"mode": "flying", "modes": ["onFoot", "flying"]}})");
        const auto *two = f.registry.get<LocomotionComponent>(both);
        REQUIRE(two != nullptr);
        CHECK(std::holds_alternative<Flying>(two->mode));
        CHECK(two->modes.has(LocomotionKind::OnFoot));
        CHECK(two->modes.has(LocomotionKind::Flying));

        const EntityID walker = f.spawn(R"({"wander": {"speed": 60}, "locomotion": {"mode": "onFoot"}})");
        CHECK(std::holds_alternative<OnFoot>(f.registry.get<LocomotionComponent>(walker)->mode));
    }

    TEST_CASE("locomotion names known modes, lists its own, and needs a mover")
    {
        Fixture f;
        const std::string expected = "expected \"onFoot\" or \"flying\", got ";
        CHECK(f.errors(R"({"wander": {"speed": 60}, "locomotion": {"mode": "swimming"}})") ==
              Errors{"components.locomotion.mode: " + expected + "\"swimming\""});
        CHECK(f.errors(R"({"wander": {"speed": 60}, "locomotion": {"mode": "flying", "modes": ["onFoot", "digging"]}})") ==
              Errors{"components.locomotion.modes[1]: " + expected + "\"digging\""});
        CHECK(f.errors(R"({"wander": {"speed": 60}, "locomotion": {"mode": "flying", "modes": ["onFoot"]}})") ==
              Errors{"components.locomotion.modes: must include its \"mode\""});
        CHECK(f.errors(R"({"locomotion": {"mode": "flying"}})") ==
              Errors{"components.locomotion: needs \"movement\" or \"wander\": only a mover has a locomotion"});
        CHECK(f.errors(R"({"wander": {"speed": 60}, "locomotion": {}})").size() == 1); // mode is required
    }

    TEST_CASE("traversal is gone: the locomotion profile says what a mover crosses (D109)")
    {
        Fixture f;
        CHECK(f.errors(R"({"traversal": {"modes": ["walking"]}})") ==
              Errors{"components.traversal: unknown component"});
    }

    TEST_CASE("an interactable needs a known interaction, a known trigger and a collider")
    {
        Fixture f;
        CHECK(f.errors(R"({"interactable": {"interaction": "giftPotion"}})") ==
              Errors{"components.interactable: needs a \"collider\" for the player to reach"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "nope"}})") ==
              Errors{"components.interactable.interaction: unknown Interaction 'nope'"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion", "trigger": "hover"}})") ==
              Errors{"components.interactable.trigger: expected one of \"press\", \"touch\", \"proximity\", got \"hover\""});
    }

    TEST_CASE("interactable options: at least one, each with a known interaction, and not mixed with the shorthand")
    {
        Fixture f;
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"options": []}})") ==
              Errors{"components.interactable.options: needs at least one option"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"options": [{"interaction": "giftPotion"}, {"interaction": "nope"}]}})") ==
              Errors{"components.interactable.options[1].interaction: unknown Interaction 'nope'"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion", "options": [{"interaction": "giftPotion"}]}})") ==
              Errors{"components.interactable.interaction: belongs in an option when there are \"options\""});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"options": [{"interaction": "giftPotion", "text": "Hi"}, {"label": "Pet"}]}})") ==
              Errors{"components.interactable.options[0].text: unknown key",
                     "components.interactable.options[1].interaction: required key is missing"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion", "label": "Talk"}})") ==
              Errors{"components.interactable.label: unknown key"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"options": [{"interaction": "giftPotion"},
                                                        {"interaction": "giftPotion", "trigger": "touch"}]}})") ==
              Errors{"components.interactable: needs a collider with \"solid\": false, or the player can't walk into it"});
    }

    TEST_CASE("a proximity option has its radius in tiles, as world px, and may have a solid collider")
    {
        Fixture f;
        const auto *interactable = f.registry.get<InteractableComponent>(f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles"},
            "interactable": {"name": "Bulbasaur", "options": [
                {"label": "Battle", "interaction": "battleThenGift"},
                {"interaction": "battleThenGift", "trigger": "proximity", "radius": 1.5}]}
        })"));
        REQUIRE(interactable != nullptr);
        REQUIRE(interactable->options.size() == 2);
        CHECK(interactable->options[0].radius == 0.f);
        CHECK(interactable->options[1].trigger == InteractableComponent::Trigger::Proximity);
        CHECK(interactable->options[1].radius == 1.5f * static_cast<float>(f.assets->tileSize()));
        CHECK_FALSE(interactable->options[1].contact.armed);

        const auto *shorthand = f.registry.get<InteractableComponent>(f.spawn(R"({
            "collider": {"size": [1, 1], "unit": "tiles"},
            "interactable": {"interaction": "giftPotion", "trigger": "proximity", "radius": 2}
        })"));
        REQUIRE(shorthand != nullptr);
        CHECK(shorthand->options[0].radius == 2.f * static_cast<float>(f.assets->tileSize()));
    }

    TEST_CASE("radius is required and > 0 for proximity, and only for proximity")
    {
        Fixture f;
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion", "trigger": "proximity"}})") ==
              Errors{"components.interactable.radius: required key is missing"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion", "trigger": "proximity", "radius": 0}})") ==
              Errors{"components.interactable.radius: must be > 0 (got 0)"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"options": [{"interaction": "giftPotion"},
                               {"interaction": "giftPotion", "trigger": "proximity", "radius": -1}]}})") ==
              Errors{"components.interactable.options[1].radius: must be > 0 (got -1)"});
        CHECK(f.errors(R"({"collider": {"size": [1, 1], "unit": "tiles"},
                           "interactable": {"interaction": "giftPotion", "radius": 2}})") ==
              Errors{"components.interactable.radius: is only for a \"proximity\" trigger"});
        CHECK(f.errors(R"({"interactable": {"interaction": "giftPotion", "trigger": "proximity", "radius": 2}})") ==
              Errors{"components.interactable: needs a \"collider\" for the player to reach"});
    }

    TEST_CASE("a world item needs a known item")
    {
        Fixture f;
        CHECK(f.errors(R"({"worldItem": {"item": "nope"}})") ==
              Errors{"components.worldItem.item: unknown Item 'nope'"});
    }
}

} // namespace pokemon_rpg
