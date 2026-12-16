// Tests for ComponentRegistry (engine/ecs/ComponentRegistry.h): one
// registration parses, checks and spawns a component. The components here
// exist only in this file. Registering a name twice asserts (which aborts), so
// it has no case.
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "engine/assets/AssetDatabase.h"
#include "engine/core/EngineConfig.h"
#include "engine/ecs/ComponentRegistry.h"

namespace engine
{
namespace
{
    using Errors = std::vector<std::string>;
    using nlohmann::json;

    // "health": what the file says, and the ECS component made from it.
    struct HealthDef
    {
        int max = 0;
    };
    struct Health
    {
        int current = 0;
        int max = 0;
    };

    void addHealth(ComponentRegistry &components)
    {
        components.add<HealthDef>(
            "health", [](JsonReader &in) { return HealthDef{in.required<int>("max")}; },
            [](const HealthDef &d, ComponentCheck &check) { check.expect(d.max >= 1, "max must be >= 1"); },
            [](const HealthDef &d, SpawnContext &ctx) { ctx.add<Health>(d.max, d.max); });
    }

    // "picture" and "box": the box reads the picture's scale.
    struct PictureDef
    {
        float scale = 1.f;
    };
    struct BoxDef
    {
        float width = 0.f;
    };
    struct Box
    {
        float width = 0.f;
    };

    void addPicture(ComponentRegistry &components)
    {
        components.add<PictureDef>(
            "picture", [](JsonReader &in) { return PictureDef{in.optional("scale", 1.f)}; },
            [](const PictureDef &, ComponentCheck &) {}, [](const PictureDef &, SpawnContext &) {});
    }

    void addBox(ComponentRegistry &components)
    {
        components.add<BoxDef>(
            "box", [](JsonReader &in) { return BoxDef{in.required<float>("width")}; },
            [](const BoxDef &, ComponentCheck &) {},
            [](const BoxDef &d, SpawnContext &ctx)
            {
                const PictureDef *picture = ctx.def<PictureDef>();
                ctx.add<Box>(d.width * (picture ? picture->scale : 1.f));
            });
    }

    // "walk" and "drift" both need a Speed; walk sets it, drift only ensures it.
    struct WalkDef
    {
    };
    struct DriftDef
    {
    };
    struct Speed
    {
        int value = 1;
    };

    void addWalk(ComponentRegistry &components)
    {
        components.add<WalkDef>(
            "walk", [](JsonReader &) { return WalkDef{}; }, [](const WalkDef &, ComponentCheck &) {},
            [](const WalkDef &, SpawnContext &ctx) { ctx.add<Speed>(7); });
    }

    void addDrift(ComponentRegistry &components)
    {
        components.add<DriftDef>(
            "drift", [](JsonReader &) { return DriftDef{}; }, [](const DriftDef &, ComponentCheck &) {},
            [](const DriftDef &, SpawnContext &ctx) { ctx.ensure<Speed>(); });
    }

    Errors parseErrors(const ComponentRegistry &components, const json &value)
    {
        const AssetDatabase assets(EngineConfig{});
        const auto defs = components.parse(value, "components", assets);
        return defs.ok() ? Errors{} : defs.error();
    }

    // Spawns entities from JSON into its own registry.
    struct World
    {
        Registry registry;
        AssetDatabase assets{EngineConfig{}};

        EntityID spawn(const ComponentRegistry &components, const json &value)
        {
            const auto defs = components.parse(value, "components", assets);
            REQUIRE(defs.ok());
            const EntityID entity = registry.create();
            components.spawn(defs.value(), registry, entity, assets);
            return entity;
        }
    };
}

TEST_SUITE("ComponentRegistry")
{
    TEST_CASE("a registered component is spawned from JSON")
    {
        ComponentRegistry components;
        addHealth(components);
        CHECK(components.contains("health"));
        CHECK_FALSE(components.contains("mana"));

        World world;
        const EntityID entity = world.spawn(components, {{"health", {{"max", 20}}}});
        const Health *health = world.registry.get<Health>(entity);
        REQUIRE(health != nullptr);
        CHECK(health->current == 20);
        CHECK(health->max == 20);
    }

    TEST_CASE("only the components the JSON names are spawned")
    {
        ComponentRegistry components;
        addHealth(components);
        addBox(components);

        World world;
        const EntityID entity = world.spawn(components, {{"box", {{"width", 2}}}});
        CHECK(world.registry.has<Box>(entity));
        CHECK_FALSE(world.registry.has<Health>(entity));
    }

    TEST_CASE("one set of definitions spawns any number of entities")
    {
        ComponentRegistry components;
        addHealth(components);
        World world;
        const auto defs = components.parse({{"health", {{"max", 5}}}}, "components", world.assets);
        REQUIRE(defs.ok());
        CHECK(defs.value().size() == 1);
        const EntityID first = world.registry.create();
        const EntityID second = world.registry.create();
        components.spawn(defs.value(), world.registry, first, world.assets);
        components.spawn(defs.value(), world.registry, second, world.assets);
        world.registry.get<Health>(first)->current = 1;
        CHECK(world.registry.get<Health>(second)->current == 5);
    }

    TEST_CASE("every problem of every component is reported in one pass")
    {
        ComponentRegistry components;
        addHealth(components);
        addBox(components);
        addPicture(components);
        const json value = json::parse(R"({
            "box": {"widht": 2},
            "health": {"max": 0},
            "helth": {"max": 1},
            "picture": {"scale": "big"}
        })");
        CHECK(parseErrors(components, value) == Errors{"components.health: max must be >= 1",
                                                       "components.box.width: required key is missing",
                                                       "components.box.widht: unknown key",
                                                       "components.picture.scale: expected a number, got \"big\"",
                                                       "components.helth: unknown component"});
    }

    TEST_CASE("a component that doesn't parse isn't checked")
    {
        ComponentRegistry components;
        addHealth(components);
        // The placeholder max of 0 would also fail the check.
        CHECK(parseErrors(components, {{"health", json::object()}}) ==
              Errors{"components.health.max: required key is missing"});
    }

    TEST_CASE("components and each component must be objects")
    {
        ComponentRegistry components;
        addHealth(components);
        CHECK(parseErrors(components, 3) == Errors{"components: expected an object, got 3"});
        CHECK(parseErrors(components, {{"health", true}}) ==
              Errors{"components.health: expected an object, got true"});
    }

    TEST_CASE("def finds another component's definition in either registration order")
    {
        ComponentRegistry components;
        SUBCASE("picture first")
        {
            addPicture(components);
            addBox(components);
        }
        SUBCASE("box first")
        {
            addBox(components);
            addPicture(components);
        }

        World world;
        const EntityID scaled = world.spawn(components, {{"box", {{"width", 4}}}, {"picture", {{"scale", 0.5}}}});
        CHECK(world.registry.get<Box>(scaled)->width == 2.f);
        const EntityID alone = world.spawn(components, {{"box", {{"width", 4}}}});
        CHECK(world.registry.get<Box>(alone)->width == 4.f);
    }

    TEST_CASE("a check sees the other components' definitions in either registration order")
    {
        ComponentRegistry components;
        // "box" may be no wider than its picture's scale allows.
        auto addCheckedBox = [&components]
        {
            components.add<BoxDef>(
                "box", [](JsonReader &in) { return BoxDef{in.required<float>("width")}; },
                [](const BoxDef &d, ComponentCheck &check)
                {
                    const PictureDef *picture = check.def<PictureDef>();
                    if (picture && d.width * picture->scale > 1.f)
                        check.error("too wide for its picture");
                },
                [](const BoxDef &, SpawnContext &) {});
        };
        SUBCASE("picture first")
        {
            addPicture(components);
            addCheckedBox();
        }
        SUBCASE("box first")
        {
            addCheckedBox();
            addPicture(components);
        }

        CHECK(parseErrors(components, {{"box", {{"width", 4}}}, {"picture", {{"scale", 0.5}}}}) ==
              Errors{"components.box: too wide for its picture"});
        CHECK(parseErrors(components, {{"box", {{"width", 2}}}, {"picture", {{"scale", 0.5}}}}).empty());
        CHECK(parseErrors(components, {{"box", {{"width", 4}}}}).empty()); // no picture: nothing to compare
        // A picture that doesn't parse isn't seen.
        CHECK(parseErrors(components, {{"box", {{"width", 4}}}, {"picture", {{"scale", "big"}}}}) ==
              Errors{"components.picture.scale: expected a number, got \"big\""});
    }

    TEST_CASE("ensure adds a component only if it is absent")
    {
        ComponentRegistry components;
        SUBCASE("the component that sets it first")
        {
            addWalk(components);
            addDrift(components);
        }
        SUBCASE("the component that ensures it first")
        {
            addDrift(components);
            addWalk(components);
        }

        World world;
        const EntityID both = world.spawn(components, {{"walk", json::object()}, {"drift", json::object()}});
        CHECK(world.registry.get<Speed>(both)->value == 7);
        const EntityID drifting = world.spawn(components, {{"drift", json::object()}});
        CHECK(world.registry.get<Speed>(drifting)->value == 1);
    }
}

} // namespace engine
