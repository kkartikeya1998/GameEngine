// Tests for WarpSystem (pokemon_rpg/ecs/interaction/WarpSystem.h): when walking into
// a warp asks for a map change, and the enter rule of TriggerContact.
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "engine/ecs/Registry.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "pokemon_rpg/ecs/interaction/WarpComponent.h"
#include "pokemon_rpg/ecs/interaction/WarpSystem.h"

namespace pokemon_rpg
{
using engine::CollisionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;

namespace
{
    constexpr float T = 64.f;
    using Change = std::pair<std::string, std::string>;

    struct Fixture
    {
        Registry registry;
        EntityID player;
        std::vector<Change> changes;
        MapChangeFn changeMap = [this](const std::string &scene, const std::string &spawn)
        { changes.emplace_back(scene, spawn); };

        Fixture() { player = box(5 * T, 5 * T); }

        // An entity whose 32px box has its feet at (x, y).
        EntityID box(float x, float y)
        {
            EntityID id = registry.create();
            registry.add<PositionComponent>(id, x, y);
            registry.add<CollisionComponent>(id, 0.f, 0.f, 32.f, 32.f, false);
            return id;
        }

        EntityID warp(float x, float y, const std::string &scene, const std::string &spawn = "default")
        {
            EntityID id = box(x, y);
            registry.add<WarpComponent>(id, scene, spawn);
            return id;
        }

        void moveTo(float x, float y)
        {
            auto *pos = registry.get<PositionComponent>(player);
            pos->x = x;
            pos->y = y;
        }

        // One step; the changes it asked for.
        std::vector<Change> step(bool scriptRunning = false)
        {
            changes.clear();
            WarpSystem::update(registry, player, scriptRunning, changeMap);
            return changes;
        }
    };
}

TEST_SUITE("WarpSystem")
{
    TEST_CASE("walking into a warp asks for its scene and spawn once, and again only after leaving it")
    {
        Fixture f;
        f.warp(8 * T, 8 * T, "forest", "gate");
        CHECK(f.step().empty()); // outside: armed

        f.moveTo(8 * T + 10.f, 8 * T);
        CHECK(f.step() == std::vector<Change>{{"forest", "gate"}});
        CHECK(f.step().empty()); // still inside

        f.moveTo(5 * T, 5 * T);
        CHECK(f.step().empty());
        f.moveTo(8 * T, 8 * T);
        CHECK(f.step().size() == 1);
    }

    TEST_CASE("a player who arrives on a warp has to leave it before it takes them anywhere")
    {
        Fixture f;
        f.warp(5 * T, 5 * T, "forest"); // new, like every entity after a map change, under the player
        CHECK(f.step().empty());
        CHECK(f.step().empty());
        f.moveTo(2 * T, 2 * T);
        CHECK(f.step().empty());
        f.moveTo(5 * T, 5 * T);
        CHECK(f.step() == std::vector<Change>{{"forest", "default"}});
    }

    TEST_CASE("a warp entered while a script runs is ignored until the player leaves and comes back")
    {
        Fixture f;
        f.warp(8 * T, 8 * T, "forest");
        CHECK(f.step(true).empty());
        f.moveTo(8 * T, 8 * T);
        CHECK(f.step(true).empty());
        CHECK(f.step(false).empty()); // the script ended, the player is still inside
        f.moveTo(5 * T, 5 * T);
        CHECK(f.step(false).empty());
        f.moveTo(8 * T, 8 * T);
        CHECK(f.step(false).size() == 1);
    }

    TEST_CASE("of warps entered in the same step, only the lower id asks for a change")
    {
        Fixture f;
        const EntityID first = f.warp(8 * T - 10.f, 8 * T, "first");
        const EntityID second = f.warp(8 * T + 10.f, 8 * T, "second");
        REQUIRE(first.index < second.index);
        CHECK(f.step().empty());
        f.moveTo(8 * T, 8 * T);
        CHECK(f.step() == std::vector<Change>{{"first", "default"}});
    }

    TEST_CASE("nothing happens for a player without a box, or a warp without one")
    {
        Fixture f;
        const EntityID boxless = f.registry.create();
        f.registry.add<PositionComponent>(boxless, 5 * T, 5 * T);
        f.registry.add<WarpComponent>(boxless, "nowhere", "default");
        CHECK(f.step().empty());
        f.moveTo(2 * T, 2 * T);
        CHECK(f.step().empty());
        f.moveTo(5 * T, 5 * T);
        CHECK(f.step().empty());

        Fixture g;
        g.warp(8 * T, 8 * T, "forest");
        g.registry.remove<CollisionComponent>(g.player);
        CHECK(g.step().empty());
        g.moveTo(8 * T, 8 * T);
        CHECK(g.step().empty());
    }
}

} // namespace pokemon_rpg
