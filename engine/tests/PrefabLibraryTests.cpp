// Tests for PrefabLibrary (engine/ecs/PrefabLibrary.h): loading, extends,
// merging, templates, spawning and compiling with overrides. The components
// here exist only in this file; each case writes its prefabs to a temp folder.
#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

#include "TempFolder.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/components/PositionComponent.h"

namespace engine
{
namespace
{
    using Errors = std::vector<std::string>;
    using nlohmann::json;

    struct StatsDef
    {
        int health = 0;
        int speed = 0;
        std::vector<std::string> tags;
    };
    struct Stats
    {
        StatsDef values;
    };
    struct LabelDef
    {
        std::string text;
    };
    struct Label
    {
        std::string text;
    };

    // "stats" (health required) and "label" (text required).
    ComponentRegistry makeComponents()
    {
        ComponentRegistry components;
        components.add<StatsDef>(
            "stats",
            [](JsonReader &in)
            {
                return StatsDef{in.required<int>("health"), in.optional("speed", 1),
                                in.optional("tags", std::vector<std::string>{})};
            },
            [](const StatsDef &d, ComponentCheck &check) { check.expect(d.health >= 1, "health must be >= 1"); },
            [](const StatsDef &d, SpawnContext &ctx) { ctx.add<Stats>(d); });
        components.add<LabelDef>(
            "label", [](JsonReader &in) { return LabelDef{in.required<std::string>("text")}; },
            [](const LabelDef &, ComponentCheck &) {},
            [](const LabelDef &d, SpawnContext &ctx) { ctx.add<Label>(d.text); });
        return components;
    }

    // A prefab folder and everything needed to load and spawn from it.
    struct Fixture
    {
        explicit Fixture(const std::string &name) : folder("prefabs_" + name) {}

        void prefab(const std::string &id, const std::string &text) { folder.write(id + ".prefab.json", text); }

        Result<PrefabLibrary, Errors> load() const
        {
            return PrefabLibrary::load(folder.path(), JsonMetadataSource{}, components, assets);
        }

        // For folders whose prefabs are all valid.
        PrefabLibrary library() const
        {
            auto loaded = load();
            const std::string first = loaded.ok() ? "" : loaded.error().front();
            REQUIRE_MESSAGE(loaded.ok(), first);
            return std::move(loaded).value();
        }

        Errors errors() const
        {
            const auto loaded = load();
            return loaded.ok() ? Errors{} : loaded.error();
        }

        // "<file>: <message>", as load() reports it.
        std::string at(const std::string &id, const std::string &message) const
        {
            return (folder.path() / (id + ".prefab.json")).generic_string() + ": " + message;
        }

        TempFolder folder;
        ComponentRegistry components = makeComponents();
        AssetDatabase assets{EngineConfig{}};
        Registry registry;
    };

    Errors compileErrors(const PrefabLibrary &library, const std::string &id, const json &overrides)
    {
        const auto defs = library.compile(id, overrides, "entities[2]");
        return defs.ok() ? Errors{} : defs.error();
    }
}

TEST_SUITE("PrefabLibrary")
{
    TEST_CASE("a prefab spawns its components at the position")
    {
        Fixture f("spawn");
        f.prefab("props/sign", R"({"components": {"stats": {"health": 5}, "label": {"text": "hi"}}})");
        const PrefabLibrary library = f.library();
        CHECK(library.size() == 1);
        CHECK(library.contains("props/sign"));

        const auto entity = library.spawn(f.registry, "props/sign", {12.f, 34.f});
        REQUIRE(entity.ok());
        const PositionComponent *position = f.registry.get<PositionComponent>(entity.value());
        REQUIRE(position != nullptr);
        CHECK(position->x == 12.f);
        CHECK(position->y == 34.f);
        REQUIRE(f.registry.has<Stats>(entity.value()));
        CHECK(f.registry.get<Stats>(entity.value())->values.health == 5);
        REQUIRE(f.registry.has<Label>(entity.value()));
        CHECK(f.registry.get<Label>(entity.value())->text == "hi");
    }

    TEST_CASE("apply replaces the components it defines on an existing entity and keeps the others")
    {
        Fixture f("apply");
        f.prefab("looks/big", R"({"components": {"stats": {"health": 9}}})");
        f.prefab("props/sign", R"({"components": {"stats": {"health": 5}, "label": {"text": "hi"}}})");
        const PrefabLibrary library = f.library();
        const auto entity = library.spawn(f.registry, "props/sign", {12.f, 34.f});
        REQUIRE(entity.ok());

        const auto look = library.compile("looks/big", json::object(), "look");
        REQUIRE(look.ok());
        library.apply(f.registry, entity.value(), look.value());

        REQUIRE(f.registry.has<Stats>(entity.value()));
        CHECK(f.registry.get<Stats>(entity.value())->values.health == 9);
        REQUIRE(f.registry.has<Label>(entity.value()));
        CHECK(f.registry.get<Label>(entity.value())->text == "hi");
        CHECK(f.registry.get<PositionComponent>(entity.value())->x == 12.f);
    }

    TEST_CASE("extends merges over two levels")
    {
        Fixture f("two_levels");
        // Named so that the children are read before their parents.
        f.prefab("c_base", R"({"components": {"stats": {"health": 5, "speed": 2, "tags": ["a", "b"]},
                                              "label": {"text": "base"}}})");
        f.prefab("b_middle", R"({"extends": "c_base", "components": {"stats": {"speed": 3}}})");
        f.prefab("a_leaf", R"({"extends": "b_middle", "components": {"stats": {"tags": ["c"]}, "label": null}})");
        const PrefabLibrary library = f.library();

        const auto leaf = library.spawn(f.registry, "a_leaf", {});
        REQUIRE(leaf.ok());
        const Stats *stats = f.registry.get<Stats>(leaf.value());
        REQUIRE(stats != nullptr);
        CHECK(stats->values.health == 5);                            // from the grandparent
        CHECK(stats->values.speed == 3);                             // from the parent
        CHECK(stats->values.tags == std::vector<std::string>{"c"}); // an array is replaced, not joined
        CHECK_FALSE(f.registry.has<Label>(leaf.value()));            // null removes a component

        const auto base = library.spawn(f.registry, "c_base", {});
        REQUIRE(base.ok());
        CHECK(f.registry.get<Stats>(base.value())->values.speed == 2); // the parent itself is unchanged
        CHECK(f.registry.has<Label>(base.value()));
    }

    TEST_CASE("null removes one key, which goes back to its default")
    {
        Fixture f("null_key");
        f.prefab("base", R"({"components": {"stats": {"health": 5, "speed": 2}}})");
        f.prefab("child", R"({"extends": "base", "components": {"stats": {"speed": null}}})");
        const PrefabLibrary library = f.library();
        const auto child = library.spawn(f.registry, "child", {});
        REQUIRE(child.ok());
        CHECK(f.registry.get<Stats>(child.value())->values.speed == 1);
    }

    TEST_CASE("a cycle is reported once, and what extends it is skipped")
    {
        Fixture f("cycle");
        f.prefab("a", R"({"extends": "b", "components": {}})");
        f.prefab("b", R"({"extends": "c", "components": {}})");
        f.prefab("c", R"({"extends": "a", "components": {}})");
        f.prefab("d", R"({"extends": "a", "components": {}})");
        f.prefab("self", R"({"extends": "self", "components": {}})");
        CHECK(f.errors() == Errors{f.at("c", "extends: cycle: c -> a -> b -> c"),
                                   f.at("self", "extends: cycle: self -> self")});
    }

    TEST_CASE("every problem of every file is listed with its file and path")
    {
        Fixture f("all_errors");
        f.prefab("bad_value", R"({"components": {"stats": {"health": 0}, "labell": {}}})");
        f.prefab("no_components", R"({"component": {}})");
        f.prefab("no_parent", R"({"extends": "nobody", "components": {}})");
        f.prefab("not_object", R"([1])");
        f.prefab("null_typo", R"({"components": {"lable": null}})");
        f.prefab("wrong_types", R"({"extends": 3, "template": "yes", "components": []})");
        CHECK(f.errors() == Errors{f.at("no_components", "components: required key is missing"),
                                   f.at("no_components", "component: unknown key"),
                                   f.at("not_object", "expected an object, got an array of 1"),
                                   f.at("wrong_types", "extends: expected a string, got 3"),
                                   f.at("wrong_types", "template: expected true or false, got \"yes\""),
                                   f.at("wrong_types", "components: expected an object, got an array of 0"),
                                   f.at("bad_value", "components.stats: health must be >= 1"),
                                   f.at("bad_value", "components.labell: unknown component"),
                                   f.at("no_parent", "extends: unknown prefab 'nobody'"),
                                   f.at("null_typo", "components.lable: unknown component")});
    }

    TEST_CASE("malformed JSON is an error that names the file")
    {
        Fixture f("malformed");
        f.prefab("broken", "{ nope");
        f.prefab("child", R"({"extends": "broken", "components": {}})"); // not reported as well
        const Errors errors = f.errors();
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].starts_with(f.at("broken", "")));
    }

    TEST_CASE("an inherited problem is listed for the parent only")
    {
        Fixture f("inherited");
        f.prefab("base", R"({"components": {"stats": {"health": "lots"}}})");
        f.prefab("child", R"({"extends": "base", "components": {"label": {}}})");
        CHECK(f.errors() == Errors{f.at("base", "components.stats.health: expected an integer, got \"lots\""),
                                   f.at("child", "components.label.text: required key is missing")});
    }

    TEST_CASE("a template may miss required keys, but nothing else may be wrong with it")
    {
        Fixture f("template_errors");
        f.prefab("base", R"({"template": true, "components": {"stats": {"speed": "fast"}, "label": {"txt": 1}}})");
        CHECK(f.errors() == Errors{f.at("base", "components.stats.speed: expected an integer, got \"fast\""),
                                   f.at("base", "components.label.txt: unknown key")});
    }

    TEST_CASE("a template is completed by the prefab that extends it")
    {
        Fixture f("template_complete");
        f.prefab("base", R"({"template": true, "components": {"stats": {"speed": 4}}})");
        f.prefab("child", R"({"extends": "base", "components": {"stats": {"health": 9}}})");
        const PrefabLibrary library = f.library();

        const auto child = library.spawn(f.registry, "child", {});
        REQUIRE(child.ok());
        CHECK(f.registry.get<Stats>(child.value())->values.health == 9);
        CHECK(f.registry.get<Stats>(child.value())->values.speed == 4);
    }

    TEST_CASE("a template that stays incomplete is an error where it is used")
    {
        Fixture f("template_incomplete");
        f.prefab("base", R"({"template": true, "components": {"stats": {"speed": 4}}})");
        SUBCASE("by a prefab; \"template\" isn't inherited")
        {
            f.prefab("child", R"({"extends": "base", "components": {}})");
            CHECK(f.errors() == Errors{f.at("child", "components.stats.health: required key is missing")});
        }
        SUBCASE("by a placement")
        {
            const PrefabLibrary library = f.library();
            CHECK(compileErrors(library, "base", json::object()) ==
                  Errors{"entities[2].components.stats.health: required key is missing"});
            CHECK(compileErrors(library, "base", {{"stats", {{"health", 1}}}}).empty());
        }
    }

    TEST_CASE("spawning an unknown prefab or a template fails and creates nothing")
    {
        Fixture f("spawn_fails");
        f.prefab("base", R"({"template": true, "components": {"stats": {"health": 1}}})");
        const PrefabLibrary library = f.library();

        const auto unknown = library.spawn(f.registry, "nobody", {});
        REQUIRE_FALSE(unknown.ok());
        CHECK(unknown.error().code == AssetErrorCode::UnknownId);
        const auto alone = library.spawn(f.registry, "base", {});
        REQUIRE_FALSE(alone.ok());
        CHECK(alone.error().code == AssetErrorCode::SchemaMismatch);
        CHECK(f.registry.collect<PositionComponent>().empty());
    }

    TEST_CASE("compile merges an override and leaves the prefab as it was")
    {
        Fixture f("compile");
        f.prefab("npc", R"({"components": {"stats": {"health": 5, "speed": 2}, "label": {"text": "npc"}}})");
        const PrefabLibrary library = f.library();

        const auto defs = library.compile("npc", {{"stats", {{"speed", 8}}}, {"label", nullptr}}, "entities[0]");
        REQUIRE(defs.ok());
        const EntityID placed = library.spawn(f.registry, defs.value(), {1.f, 2.f});
        CHECK(f.registry.get<PositionComponent>(placed)->x == 1.f);
        CHECK(f.registry.get<Stats>(placed)->values.health == 5);
        CHECK(f.registry.get<Stats>(placed)->values.speed == 8);
        CHECK_FALSE(f.registry.has<Label>(placed));

        const auto plain = library.spawn(f.registry, "npc", {});
        REQUIRE(plain.ok());
        CHECK(f.registry.get<Stats>(plain.value())->values.speed == 2);
        CHECK(f.registry.has<Label>(plain.value()));
    }

    TEST_CASE("compile reports every problem under the placement's path")
    {
        Fixture f("compile_errors");
        f.prefab("npc", R"({"components": {"stats": {"health": 5}}})");
        const PrefabLibrary library = f.library();

        CHECK(compileErrors(library, "nobody", json::object()) ==
              Errors{"entities[2].prefab: unknown prefab 'nobody'"});
        CHECK(compileErrors(library, "npc", 7) == Errors{"entities[2].components: expected an object, got 7"});
        CHECK(compileErrors(library, "npc", {{"stats", {{"health", 0}}}, {"hat", nullptr}, {"label", {{"txt", 1}}}}) ==
              Errors{"entities[2].components.hat: unknown component",
                     "entities[2].components.stats: health must be >= 1",
                     "entities[2].components.label.text: required key is missing",
                     "entities[2].components.label.txt: unknown key"});
    }

    TEST_CASE("a missing folder is an empty library")
    {
        Fixture f("missing_folder");
        const auto loaded =
            PrefabLibrary::load(f.folder.path() / "nowhere", JsonMetadataSource{}, f.components, f.assets);
        REQUIRE(loaded.ok());
        CHECK(loaded.value().size() == 0);
    }
}

} // namespace engine
