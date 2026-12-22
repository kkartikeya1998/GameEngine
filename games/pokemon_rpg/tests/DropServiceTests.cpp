// Tests for DropService (pokemon_rpg/domain/items/DropService.h, battle_state
// BS07): who leaves what, with which chance and where, against a fake
// INavigationQuery; then in a GameSession: picked up in the battle that goes on,
// inside a team's field, and not on a map that was loaded in the same tick. The species
// and prefabs are written to a temp folder, beside the assets of TestSession.
#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "TempFolder.h"
#include "TestAssets.h"
#include "TestPresenter.h"
#include "TestSession.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/events/EventBus.h"
#include "engine/math/Rect.h"
#include "engine/physics/SpatialIndex.h"
#include "engine/time/FrameTime.h"
#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/items/DropService.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/interaction/DroppedComponent.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/InteractionEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/session/SessionContent.h"
#include "pokemon_rpg/world/INavigationQuery.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AssetDatabase;
using engine::CollisionComponent;
using engine::ComponentRegistry;
using engine::EngineConfig;
using engine::EntityID;
using engine::EventBus;
using engine::FloatRect;
using engine::FrameTime;
using engine::JsonMetadataSource;
using engine::NullEntity;
using engine::PositionComponent;
using engine::Random;
using engine::Registry;
using engine::SpatialIndex;
using engine::TempFolder;
using engine::Vec2f;
using engine::Volume;

namespace
{
    constexpr float kTile = 64.f;

    std::string species(const std::string &drops)
    {
        return R"({"types": ["normal"], "height": 1, "base": {"hp": 45, "attack": 49, "defense": 49, "spAttack": 65,
            "spDefense": 65, "speed": 45}, "moves": ["tackle"], "baseExp": 50, "growth": "mediumFast")" +
               (drops.empty() ? std::string() : ", \"drops\": " + drops) + "}";
    }

    std::string scene(const std::string &spawn, const std::string &areas, const std::string &entities)
    {
        std::string rows;
        for (int y = 0; y < 12; ++y)
        {
            rows += y == 0 ? "[" : ", [";
            for (int x = 0; x < 20; ++x)
                rows += x == 0 ? "0" : ", 0";
            rows += "]";
        }
        return R"({"name": "S", "size": [20, 12], "spawns": {"default": )" + spawn + "}, \"areas\": " + areas +
               R"(, "layers": [{"name": "ground", "tileset": "grass", "tiles": [)" + rows + "]}], \"entities\": [" +
               entities + "]}";
    }

    // Species: "sure" always drops 2 potions, "maybe" a potion in half of the cases,
    // "never" nothing, "both" a potion and 3 balls. A team's members drop 2 balls a level, always. In
    // "start" a wild "sure" and the leader (a "sure", level 5) of a "never" (level
    // 6) and a "sure" (level 7); the field is at (8, 4), 6 x 3 tiles. "second" is empty.
    struct Content
    {
        TempFolder root;
        AssetDatabase assets{config()};
        Random random{1};
        ComponentRegistry components;
        ContentManifest manifest;
        SessionContent content; // after the members load() fills and it refers to

        static constexpr Vec2f kWild{1024.f, 576.f};
        static constexpr Vec2f kLeader{448.f, 352.f};

        explicit Content(const std::string &name) : root(name), content(load()) {}

        static EngineConfig config()
        {
            EngineConfig config;
            config.tileSize = static_cast<int>(kTile);
            return config;
        }

        SessionContent load()
        {
            root.write("species/sure.species.json", species(R"([{"item": "potion", "quantity": 2, "chance": 1}])"));
            root.write("species/maybe.species.json", species(R"([{"item": "potion", "chance": 0.5}])"));
            root.write("species/never.species.json", species(""));
            root.write("species/both.species.json",
                       species(R"([{"item": "potion", "chance": 1}, {"item": "ball", "quantity": 3, "chance": 1}])"));
            const std::string box = R"("collider": {"size": [0.25, 0.25], "unit": "tiles"})";
            for (const char *item : {"potion", "ball"})
                root.write(std::string("prefabs/items/") + item + ".prefab.json",
                           R"({"components": {"collider": {"size": [0.25, 0.25], "unit": "tiles", "solid": false},
                               "worldItem": {"item": ")" + std::string(item) + "\"}}}");
            root.write("prefabs/player.prefab.json", R"({"components": {)" + box + R"(,
                "movement": {"speed": 128}, "playerControl": {}, "inventory": {},
                "creature": {"species": "never", "level": [10, 10]}}})");
            root.write("prefabs/leader.prefab.json", R"({"components": {)" + box + R"(,
                "movement": {"speed": 60}, "creature": {"species": "sure", "level": [5, 5]},
                "interactable": {"interaction": "battleThenGift"}}})");
            root.write("prefabs/wild.prefab.json", R"({"components": {)" + box + R"(,
                "creature": {"species": "sure", "level": [3, 3]}, "wild": {}}})");
            root.write("prefabs/creatures/trained_base.prefab.json",
                       R"({"template": true, "components": {"movement": {"speed": 60}}})");
            for (const char *id : {"sure", "never"})
                root.write(std::string("prefabs/forms/") + id + ".prefab.json", R"({"components": {)" + box + "}}");
            root.write("scenes/start.scene.json",
                       scene("[7, 6.5]", R"({"pond": {"at": [8, 4], "size": [6, 3]}})", R"(
                {"id": "leader", "prefab": "leader", "at": [7, 5.5], "components": {"team": {"field": "pond", "members": [
                    {"species": "never", "level": 6}, {"species": "sure", "level": 7}]}}},
                {"prefab": "wild", "at": [16, 9]})"));
            root.write("scenes/second.scene.json", scene("[3, 3]", "{}", ""));

            GameAssets::registerSections(assets);
            const std::string own = root.path().string();
            TestAssets::load(assets, {"scripts", "session", "creatures", own.c_str()});
            assets.finalize();
            engine::registerEngineComponents(components);
            registerGameComponents(components, random);
            manifest.startScene = "start";
            manifest.player = "player";
            manifest.teamDrops = TeamDropConfig{"ball", 2, 1.f};
            return SessionContent::load(root.path(), manifest, JsonMetadataSource{}, components, assets);
        }
    };

    struct Lying
    {
        EntityID id;
        std::string item;
        int quantity = 0;
        Vec2f at;
        bool dropped = false;
    };

    std::vector<Lying> lying(const Registry &registry)
    {
        std::vector<Lying> out;
        registry.each<WorldItemComponent, PositionComponent>(
            [&](EntityID id, const WorldItemComponent &item, const PositionComponent &at)
        { out.push_back({id, item.itemId, item.quantity, {at.x, at.y}, registry.has<DroppedComponent>(id)}); });
        return out;
    }

    // Open ground from (0, 0) on, but for water left of x 200, which only a flyer
    // crosses, and one solid body, that of `body`, around (400, 400).
    struct FakeNavigation final : INavigationQuery
    {
        EntityID body = NullEntity;
        bool walled = false; // nothing is free anywhere

        bool inBounds(const AABB &box) const override { return !walled && box.x >= 0.f && box.y >= 0.f; }
        bool isPassable(const AABB &box, Traversal traversal) const override
        {
            return box.x >= 200.f || any(traversal & Traversal::Flying);
        }
        bool isBlocked(const Volume &volume, EntityID self) const override
        {
            return self != body && volume.footprint.intersects(AABB{390.f, 380.f, 20.f, 20.f});
        }
        Floor floorUnder(const Volume &, EntityID) const override { return {}; }
    };

    struct Fixture
    {
        Content loaded;
        GameConfig config;
        Registry registry;
        SpatialIndex spatial;
        FakeNavigation navigation;
        EventBus events;
        Random random{7};
        std::optional<DropService> drops;
        EntityID player = registry.create();

        explicit Fixture(const std::string &name) : loaded(name)
        {
            config.tileSize = kTile;
            config.teamDrops = loaded.manifest.teamDrops;
            drops.emplace(registry, spatial, navigation, loaded.content.prefabs, loaded.assets, events, random, config);
        }

        OpponentDefeated wild(const char *speciesId, Vec2f at = {300.f, 300.f}) const
        {
            OpponentDefeated defeated{player, EntityID{}};
            defeated.species = loaded.assets.handle<Species>(speciesId);
            defeated.level = 4;
            defeated.wild = true;
            defeated.position = at;
            return defeated;
        }

        // Delivers it and returns everything that lies on the ground.
        std::vector<Lying> after(const OpponentDefeated &defeated)
        {
            events.publish(defeated);
            events.dispatch();
            return lying(registry);
        }

        // Whether nothing was drawn from `random`, which was seeded with 7.
        bool nothingDrawn()
        {
            Random fresh{7};
            return random.range(0, 1'000'000) == fresh.range(0, 1'000'000);
        }
    };

    // A session on "start", with the drops of its content.
    struct SessionFixture
    {
        Content loaded;
        EventBus events;
        GameConfig config = tuned();
        TestPresenter presenter;
        GameSession session;
        Registry &registry = session.world().registry();
        std::vector<OpponentDefeated> beaten;
        engine::Subscription beatenSub =
            events.subscribe<OpponentDefeated>([this](const OpponentDefeated &e) { beaten.push_back(e); });

        explicit SessionFixture(const std::string &name)
            : loaded(name), session(SessionDeps{loaded.assets, events, config, loaded.random, presenter, presenter,
                                                loaded.content},
                                    "start")
        {
        }
        SessionFixture(const SessionFixture &) = delete; // the callback captures `this`
        SessionFixture &operator=(const SessionFixture &) = delete;

        static GameConfig tuned()
        {
            GameConfig config;
            config.tileSize = kTile;
            config.battle.ending = 0.f;
            config.teamDrops = TeamDropConfig{"ball", 2, 1.f};
            return config;
        }

        EntityID at(Vec2f place) const
        {
            EntityID found = NullEntity;
            registry.each<PositionComponent>([&](EntityID id, const PositionComponent &position)
            {
                if (position.x == place.x && position.y == place.y)
                    found = id;
            });
            return found;
        }

        // One fixed step, then the events, as in the game.
        void frame()
        {
            FrameTime time;
            time.dt = time.fixedDt = 1.0 / 60.0;
            time.fixedSteps = 1;
            session.tick(time, ActorIntentComponent{});
            events.dispatch();
        }
        bool framesInto(BattlePhase phase)
        {
            for (int i = 0; i < 60 * 20 && session.battles().phase() != phase; ++i)
                frame();
            return session.battles().phase() == phase;
        }

        void fight(EntityID target)
        {
            events.publish(InteractionRequested::one(session.player(), target, "battleThenGift"));
            events.dispatch();
            REQUIRE(session.battles().isRunning());
        }

        int count(const char *item) { return session.inventory().count(session.player(), item); }
    };
}

TEST_SUITE("DropService")
{
    TEST_CASE("a wild one leaves what its species lists, where it stood, to be picked up in the battle")
    {
        Fixture f("drops_wild");
        const std::vector<Lying> items = f.after(f.wild("sure"));
        REQUIRE(items.size() == 1);
        CHECK(items[0].item == "potion");
        CHECK(items[0].quantity == 2);
        CHECK(items[0].at == Vec2f{300.f, 300.f});
        CHECK(items[0].dropped);
        CHECK(f.registry.has<DropBounceComponent>(items[0].id)); // it is in its place at once, only its picture bounces
        CHECK(f.spatial.contains(items[0].id));
        CHECK_FALSE(f.registry.get<CollisionComponent>(items[0].id)->solid);
        CHECK(f.nothingDrawn()); // a chance of 1 is no chance
    }

    TEST_CASE("each entry of a species is rolled on its own")
    {
        Fixture f("drops_both");
        const std::vector<Lying> items = f.after(f.wild("both"));
        REQUIRE(items.size() == 2);
        CHECK(items[0].item == "potion");
        CHECK(items[0].quantity == 1);
        CHECK(items[1].item == "ball");
        CHECK(items[1].quantity == 3);
    }

    TEST_CASE("a chance of a half drops in about half of the cases")
    {
        Fixture f("drops_chance");
        for (int i = 0; i < 400; ++i)
            f.events.publish(f.wild("maybe"));
        f.events.dispatch();
        const std::size_t dropped = lying(f.registry).size();
        CHECK(dropped > 140); // six standard deviations (10) either way
        CHECK(dropped < 260);
    }

    TEST_CASE("a species without drops, a tame opponent and one without a place leave nothing, and draw nothing")
    {
        Fixture f("drops_nothing");
        CHECK(f.after(f.wild("never")).empty());
        OpponentDefeated tame = f.wild("maybe");
        tame.wild = false;
        CHECK(f.after(tame).empty());
        OpponentDefeated nowhere = f.wild("maybe");
        nowhere.position.reset();
        CHECK(f.after(nowhere).empty());
        OpponentDefeated unknown = f.wild("maybe");
        unknown.species = {};
        CHECK(f.after(unknown).empty());
        CHECK(f.nothingDrawn());
    }

    TEST_CASE("a team's leader drops what its species does, its members coins by their level (D187)")
    {
        Fixture f("drops_team");
        OpponentDefeated leader = f.wild("sure");
        leader.wild = false;
        leader.team = leader.leader = true;
        std::vector<Lying> items = f.after(leader);
        REQUIRE(items.size() == 1);
        CHECK(items[0].item == "potion");
        f.registry.destroy(items[0].id);

        OpponentDefeated member = leader;
        member.leader = false;
        items = f.after(member);
        REQUIRE(items.size() == 1);
        CHECK(items[0].item == "ball");
        CHECK(items[0].quantity == 8); // 2 a level, level 4
        CHECK(items[0].dropped);
        f.registry.destroy(items[0].id);

        f.config.teamDrops = TeamDropConfig{};
        CHECK(f.after(member).empty());
    }

    TEST_CASE("one beaten over water, or in a solid body, leaves its item at the nearest place one can walk to")
    {
        Fixture f("drops_spot");
        std::vector<Lying> items = f.after(f.wild("sure", {180.f, 300.f}));
        REQUIRE(items.size() == 1);
        CHECK(items[0].at == Vec2f{208.f, 300.f}); // its box, 16 wide, starts at 200
        f.registry.destroy(items[0].id);

        items = f.after(f.wild("sure", {400.f, 400.f}));
        REQUIRE(items.size() == 1);
        CHECK(items[0].at != Vec2f{400.f, 400.f});
        f.registry.destroy(items[0].id);

        f.navigation.body = f.player; // the player itself is in nobody's way: it picks the item up
        items = f.after(f.wild("sure", {400.f, 400.f}));
        REQUIRE(items.size() == 1);
        CHECK(items[0].at == Vec2f{400.f, 400.f});
    }

    TEST_CASE("without a place within two tiles nothing is dropped, and nothing is left over")
    {
        Fixture f("drops_no_spot");
        CHECK(f.after(f.wild("sure", {60.f, 300.f})).empty()); // the shore is 148 px away
        f.navigation.walled = true;
        CHECK(f.after(f.wild("sure")).empty());
        CHECK(f.spatial.size() == 0);
        CHECK(f.registry.collect<CollisionComponent>().empty());
    }

    TEST_CASE("nothing is dropped into a world whose player is another by now")
    {
        Fixture f("drops_cleared");
        const OpponentDefeated defeated = f.wild("sure");
        f.registry.clear();
        f.player = f.registry.create();
        CHECK(f.after(defeated).empty());
    }

    TEST_CASE("a wild one beaten in a session leaves its item on its map, and it stays there")
    {
        SessionFixture f("drops_session");
        const EntityID wild = f.at(Content::kWild);
        REQUIRE(wild != NullEntity);
        f.fight(wild);
        f.registry.get<HealthComponent>(wild)->currentHP = 0;
        f.frame();
        CHECK_FALSE(f.registry.alive(wild));
        for (int i = 0; i < 120; ++i)
            f.frame();
        const std::vector<Lying> items = lying(f.registry);
        REQUIRE(items.size() == 1);
        CHECK(items[0].at == Content::kWild);
        CHECK_FALSE(f.registry.has<DropBounceComponent>(items[0].id)); // it lies still
        CHECK(f.count("potion") == 0);
    }

    TEST_CASE("a map change in the tick of the faint: nothing lies on the new map")
    {
        SessionFixture f("drops_map");
        const EntityID wild = f.at(Content::kWild);
        f.fight(wild);
        f.registry.get<HealthComponent>(wild)->currentHP = 0;
        f.session.requestMapChange("second");
        f.frame(); // the event is delivered on the new map
        REQUIRE(f.beaten.size() == 1);
        CHECK(f.beaten[0].position == std::optional<Vec2f>{Content::kWild});
        REQUIRE(f.session.sceneId() == "second");
        CHECK(lying(f.registry).empty());
        f.frame();
        CHECK(lying(f.registry).empty());
    }

    TEST_CASE("a team's drops lie in its field, are picked up while the battle goes on, and the rest stays after it")
    {
        SessionFixture f("drops_field");
        const EntityID player = f.session.player();
        f.fight(f.at(Content::kLeader));
        std::vector<EntityID> party;
        for (const Opponent &opponent : f.session.battles().opponents())
            party.push_back(opponent.id);
        REQUIRE(party.size() == 3);
        // Beats `id` as soon as it fights; where it fell: it may have taken a step.
        const auto beat = [&](EntityID id)
        {
            REQUIRE(f.framesInto(BattlePhase::Fighting));
            f.registry.get<HealthComponent>(id)->currentHP = 0;
            f.frame();
            REQUIRE(f.beaten.back().opponent == id);
            REQUIRE(f.beaten.back().position.has_value());
            return *f.beaten.back().position;
        };
        const FloatRect field{{512.f, 256.f}, {384.f, 192.f}};

        Vec2f fell = beat(party[0]);
        CHECK(f.beaten.back().leader);
        CHECK(field.contains(fell)); // not where the leader stands in the world
        std::vector<Lying> items = lying(f.registry);
        REQUIRE(items.size() == 1);
        CHECK(items[0].item == "potion"); // the leader's
        CHECK(items[0].at == fell);

        REQUIRE(f.session.battles().phase() == BattlePhase::SendOut);
        *f.registry.get<PositionComponent>(player) = PositionComponent{items[0].at.x, items[0].at.y};
        for (int i = 0; i < 20; ++i) // it lands after 0.4 s
            f.frame();
        CHECK(f.count("potion") == 0);
        for (int i = 0; i < 10; ++i)
            f.frame();
        CHECK(f.session.battles().isRunning());
        CHECK(f.count("potion") == 2);
        CHECK(lying(f.registry).empty());
        *f.registry.get<PositionComponent>(player) = PositionComponent{800.f, 352.f};

        (void)beat(party[1]); // a "never", but members leave the team's drops
        CHECK_FALSE(f.beaten.back().leader);
        items = lying(f.registry);
        REQUIRE(items.size() == 1);
        CHECK(items[0].item == "ball");
        CHECK(items[0].quantity == 12); // level 6
        f.registry.destroy(items[0].id);

        fell = beat(party[2]); // a "sure" too, but a member
        for (int i = 0; i < 60 * 20 && f.session.battles().isRunning(); ++i)
            f.frame();
        REQUIRE_FALSE(f.session.battles().isRunning());
        items = lying(f.registry);
        REQUIRE(items.size() == 1);
        CHECK(items[0].item == "ball");
        CHECK(items[0].quantity == 14);
        CHECK(items[0].at == fell); // where it fell, though both sides are back
    }
}

} // namespace pokemon_rpg
