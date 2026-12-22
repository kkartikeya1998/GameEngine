// Tests for moves (B03): the Move kind (pokemon_rpg/content/metadata/MoveMetadata.h),
// the motion registry (MoveMotions.h) and a species' moves (Species.h).
// Fixtures: tests/game/fixtures/creatures/ (types, moves "tackle" and "ember",
// species), tests/game/fixtures/broken/moves/ and custom_motion/ (a "blink"
// move), each loaded on top of creatures/.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

#include "TempFolder.h"
#include "TestAssets.h"
#include "engine/utility/EngineExceptions.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/content/metadata/Species.h"

namespace pokemon_rpg
{
using engine::AssetLoadException;
using engine::JsonReader;
using engine::TempFolder;

namespace
{
    using Errors = std::vector<std::string>;

    std::string loadError(std::initializer_list<const char *> folders,
                          MotionRegistry motions = MotionRegistry::withBuiltinMotions())
    {
        try
        {
            (void)TestAssets::makeAssets(folders, StepRegistry::withBuiltinSteps(),
                                         ItemEffectRegistry::withBuiltinEffects(), std::move(motions));
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }

    // "\n  <file>: " for a file of fixtures/broken/moves/.
    std::string in(const std::string &file)
    {
        return "\n  " + TestAssets::fixture(("broken/moves/" + file).c_str()).generic_string() + ": ";
    }

    template <typename T>
    const T &as(const std::shared_ptr<const MoveMotion> &motion)
    {
        const T *typed = dynamic_cast<const T *>(motion.get());
        REQUIRE(typed != nullptr);
        return *typed;
    }

    // A motion only a test has.
    struct BlinkMotion : MoveMotion
    {
        float distance = 0.f;
    };
}

TEST_SUITE("Moves")
{
    TEST_CASE("a move loads with its type, category, power, cooldown and motion, and its name defaults to the id")
    {
        const auto assets = TestAssets::makeAssets({"creatures"});
        const MoveMetadata *tackle = assets->find<MoveMetadata>("tackle");
        REQUIRE(tackle != nullptr);
        CHECK(tackle->name == "Tackle");
        CHECK(tackle->type == "normal");
        CHECK(tackle->category == MoveCategory::Physical);
        CHECK(tackle->power == 40);
        CHECK(tackle->cooldown == doctest::Approx(0.8f));
        REQUIRE(tackle->motion != nullptr);
        CHECK(tackle->motion->type == "dash");
        CHECK(as<DashMotion>(tackle->motion).range == 3.f);
        CHECK(as<DashMotion>(tackle->motion).speed == 14.f);

        const MoveMetadata *ember = assets->find<MoveMetadata>("ember");
        REQUIRE(ember != nullptr);
        CHECK(ember->name == "ember");
        CHECK(ember->category == MoveCategory::Special);
    }

    TEST_CASE("a species lists its moves in slot order")
    {
        const auto assets = TestAssets::makeAssets({"creatures"});
        CHECK(assets->find<Species>("bulbasaur")->moves == std::vector<std::string>{"tackle"});
        CHECK(assets->find<Species>("charmander")->moves == std::vector<std::string>{"tackle", "ember"});
    }

    TEST_CASE("the motion is read alone: an unknown type, a missing or unknown key are reported at motion")
    {
        const MotionRegistry motions = MotionRegistry::withBuiltinMotions();
        const auto parse = [&](const char *text, Errors &errors)
        {
            const nlohmann::json json = nlohmann::json::parse(text);
            JsonReader reader(json, "", errors);
            auto motion = motions.parseEntry(reader, "motion");
            reader.finish();
            return motion;
        };

        Errors errors;
        CHECK(parse(R"({"motion": {"type": "dash", "range": 2, "speed": 5}})", errors) != nullptr);
        CHECK(errors == Errors{});
        CHECK(parse(R"({"motion": {"type": "teleport", "to": 1}})", errors) == nullptr);
        CHECK(parse(R"({"motion": {"type": "dash", "range": 2}})", errors) == nullptr);
        CHECK(parse(R"({"motion": 5})", errors) == nullptr);
        CHECK(parse(R"({})", errors) == nullptr);
        CHECK(errors == Errors{"motion.type: unknown motion type 'teleport'", "motion.speed: required key is missing",
                               "motion: expected an object, got 5", "motion: required key is missing"});
    }

    TEST_CASE("a dash's reach and windup are optional: without them it hits at any height, at once")
    {
        const MotionRegistry motions = MotionRegistry::withBuiltinMotions();
        const auto parse = [&](const char *text)
        {
            Errors errors;
            const nlohmann::json json = nlohmann::json::parse(text);
            JsonReader reader(json, "", errors);
            auto motion = motions.parseEntry(reader, "motion");
            reader.finish();
            CHECK(errors == Errors{});
            return motion;
        };

        const auto plain = parse(R"({"motion": {"type": "dash", "range": 2, "speed": 5}})");
        REQUIRE(plain != nullptr);
        CHECK_FALSE(as<DashMotion>(plain).reach.has_value());
        CHECK(as<DashMotion>(plain).windup == 0.f);

        const auto dodgeable =
            parse(R"({"motion": {"type": "dash", "range": 2, "speed": 5, "reach": 0.25, "windup": 0.35}})");
        REQUIRE(dodgeable != nullptr);
        REQUIRE(as<DashMotion>(dodgeable).reach.has_value());
        CHECK(*as<DashMotion>(dodgeable).reach == 0.25f);
        CHECK(as<DashMotion>(dodgeable).windup == 0.35f);

        // A windup of 0 is allowed (the same as none): it is >= 0, while a reach must be > 0.
        const auto noTell = parse(R"({"motion": {"type": "dash", "range": 2, "speed": 5, "windup": 0}})");
        REQUIRE(noTell != nullptr);
        CHECK(as<DashMotion>(noTell).windup == 0.f);
    }

    TEST_CASE("a wave reads its range, speed, width, depth and height in tiles - the windup is optional")
    {
        const MotionRegistry motions = MotionRegistry::withBuiltinMotions();
        Errors errors;
        const nlohmann::json json = nlohmann::json::parse(
            R"({"motion": {"type": "wave", "range": 4, "speed": 7, "width": 1.5, "depth": 0.5,
                           "height": 0.25}})");
        JsonReader reader(json, "", errors);
        const auto motion = motions.parseEntry(reader, "motion");
        reader.finish();
        CHECK(errors == Errors{});
        REQUIRE(motion != nullptr);
        const WaveMotion &wave = as<WaveMotion>(motion);
        CHECK(wave.range == 4.f);
        CHECK(wave.speed == 7.f);
        CHECK(wave.width == 1.5f);
        CHECK(wave.depth == 0.5f);
        CHECK(wave.height == 0.25f);
        CHECK(wave.windup == 0.f);
    }

    TEST_CASE("a projectile reads its range, speed, size and height in tiles, all > 0 - the windup is optional")
    {
        const auto assets = TestAssets::makeAssets({"creatures", "move_effects"});
        const auto &spit = as<ProjectileMotion>(assets->find<MoveMetadata>("spit")->motion);
        CHECK(spit.range == 3.f);
        CHECK(spit.speed == 6.f);
        CHECK(spit.size == 0.25f);
        CHECK(spit.height == 0.25f);
        CHECK(spit.windup == 0.f);

        TempFolder folder("projectile_moves");
        folder.write("moves/bad.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "projectile", "range": 0, "speed": 0, "size": 0, "height": 0, "windup": -1},
            "effects": {"hit": "fx/none", "impact": "fx/no_impact"}})");
        folder.write("moves/dash.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "dash", "range": 1, "speed": 5}, "effects": {"impact": "fx/none"}})");
        const std::string path = folder.path().string();
        const std::string error = loadError({"creatures", path.c_str()});
        CAPTURE(error);
        for (const char *line :
             {"motion.range: must be > 0 (got 0)", "motion.speed: must be > 0 (got 0)",
              "motion.size: must be > 0 (got 0)", "motion.height: must be > 0 (got 0)",
              "motion.windup: must be >= 0 (got -1)", "effects.travel: a projectile needs one",
              "effects.hit: a projectile shows its 'impact'", "effects.impact: unknown AnimationSet 'fx/no_impact'",
              "effects.impact: only a projectile has one"})
        {
            CAPTURE(line);
            CHECK(error.find(line) != std::string::npos);
        }
    }

    TEST_CASE("a burst reads its radii, height, range, delay and growth, a cone its range, width, speed, duration and height")
    {
        const auto assets = TestAssets::makeAssets({"creatures", "move_effects"});
        const auto &blast = as<BurstMotion>(assets->find<MoveMetadata>("blast")->motion);
        CHECK(blast.radius == 1.5f);
        CHECK(blast.radiusY == 0.5f);
        CHECK(blast.height == 0.25f);
        CHECK(blast.range == 2.f);
        CHECK(blast.delay == 0.1f);
        CHECK(blast.grow == 0.2f);
        CHECK(blast.windup == 0.3f);
        CHECK_FALSE(blast.groundOnly); // the default
        const auto &breath = as<ConeMotion>(assets->find<MoveMetadata>("breath")->motion);
        CHECK(breath.range == 2.f);
        CHECK(breath.width == 1.f);
        CHECK(breath.speed == 10.f);
        CHECK(breath.duration == 0.5f);
        CHECK(breath.height == 0.25f);
        CHECK(breath.windup == 0.f);

        TempFolder pools("ground_moves");
        pools.write("moves/pool.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "burst", "radius": 1, "radiusY": 1, "height": 1, "groundOnly": true}, "effects": {"burst": "fx/splash"}})");
        const std::string poolPath = pools.path().string();
        const auto pooled = TestAssets::makeAssets({"creatures", "move_effects", poolPath.c_str()});
        CHECK(as<BurstMotion>(pooled->find<MoveMetadata>("pool")->motion).groundOnly);

        TempFolder folder("burst_moves");
        folder.write("moves/burst.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "burst", "range": 0, "radius": 0, "radiusY": 0, "height": 0, "delay": -1, "grow": -1, "windup": -1}})");
        folder.write("moves/cone.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "cone", "range": 1, "width": 0, "speed": 0, "duration": 0, "height": 1},
            "effects": {"burst": "fx/none"}})");
        const std::string path = folder.path().string();
        const std::string error = loadError({"creatures", path.c_str()});
        CAPTURE(error);
        for (const char *line :
             {"motion.radius: must be > 0 (got 0)", "motion.radiusY: must be > 0 (got 0)",
              "motion.height: must be > 0 (got 0)", "motion.range: must be > 0 (got 0)",
              "motion.delay: must be >= 0 (got -1)", "motion.grow: must be >= 0 (got -1)",
              "motion.windup: must be >= 0 (got -1)", "effects.burst: a burst needs one",
              "motion.width: must be > 0 (got 0)", "motion.speed: must be > 0 (got 0)",
              "motion.duration: must be > 0 (got 0)", "effects.travel: a cone needs one",
              "effects.burst: only a burst has one"})
        {
            CAPTURE(line);
            CHECK(error.find(line) != std::string::npos);
        }
    }

    TEST_CASE("a move's knockback is optional, in tiles, and not below 0")
    {
        const auto assets = TestAssets::makeAssets({"creatures", "knockback"});
        CHECK(assets->find<MoveMetadata>("tackle")->knockback == 0.f);
        CHECK(assets->find<MoveMetadata>("shove")->knockback == 0.5f);

        TempFolder folder("knockback_moves");
        folder.write("moves/pull.move.json", R"({"type": "normal", "category": "physical", "power": 40, "cooldown": 1,
            "knockback": -1, "motion": {"type": "dash", "range": 1, "speed": 5}})");
        const std::string path = folder.path().string();
        const std::string error = loadError({"creatures", path.c_str()});
        CAPTURE(error);
        CHECK(error.find("knockback: must be >= 0 (got -1)") != std::string::npos);
    }

    TEST_CASE("a move's effects are optional - an unknown set or key is an error")
    {
        const auto assets = TestAssets::makeAssets({"creatures", "move_effects"});
        CHECK(assets->find<MoveMetadata>("splash")->effects.travel == "fx/splash");
        CHECK(assets->find<MoveMetadata>("splash")->effects.cast == "fx/splash");
        CHECK(assets->find<MoveMetadata>("splash")->effects.hit == "fx/splash");
        CHECK(assets->find<MoveMetadata>("tackle")->effects.travel.empty());
        CHECK(assets->find<MoveMetadata>("tackle")->effects.cast.empty());
        CHECK(assets->find<MoveMetadata>("tackle")->effects.hit.empty());

        TempFolder folder("move_effects_moves");
        folder.write("moves/bad.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "dash", "range": 1, "speed": 5}, "effects": {"travel": "fx/none", "cast": "fx/no_cast", "hit": "fx/no_hit"}})");
        folder.write("moves/typo.move.json", R"({"type": "normal", "category": "special", "power": 40, "cooldown": 1,
            "motion": {"type": "dash", "range": 1, "speed": 5}, "effects": {"trvel": "fx/none"}})");
        const std::string path = folder.path().string();
        const std::string error = loadError({"creatures", path.c_str()});
        CAPTURE(error);
        CHECK(error.find("effects.travel: unknown AnimationSet 'fx/none'") != std::string::npos);
        CHECK(error.find("effects.cast: unknown AnimationSet 'fx/no_cast'") != std::string::npos);
        CHECK(error.find("effects.hit: unknown AnimationSet 'fx/no_hit'") != std::string::npos);
        CHECK(error.find("effects.trvel: unknown key") != std::string::npos);
    }

    TEST_CASE("broken moves and species moves stop the load with every problem")
    {
        const std::string error = loadError({"creatures", "broken/moves"});
        const auto lists = [&](const std::string &line) { return error.find(line) != std::string::npos; };
        CAPTURE(error);

        CHECK(error.starts_with("AssetDatabase: 16 content errors:"));
        CHECK(lists(in("moves/badValues.move.json") + "type: unknown Type 'dragon'"));
        CHECK(lists(in("moves/badValues.move.json") + "power: must be between 1 and 250 (got 251)"));
        CHECK(lists(in("moves/badValues.move.json") + "cooldown: must be > 0 (got 0)"));
        CHECK(lists(in("moves/badValues.move.json") + "motion.range: must be > 0 (got 0)"));
        CHECK(lists(in("moves/badValues.move.json") + "motion.speed: must be > 0 (got -1)"));
        CHECK(lists(in("moves/badValues.move.json") + "motion.reach: must be > 0 (got 0)"));
        CHECK(lists(in("moves/badValues.move.json") + "motion.windup: must be >= 0 (got -0.1)"));
        CHECK(lists(in("moves/unknownMotion.move.json") + "motion.type: unknown motion type 'teleport'"));
        CHECK(lists(in("moves/statusMove.move.json") + "category: status moves aren't supported yet"));
        CHECK(lists(in("moves/parseErrors.move.json") +
                    "category: expected one of \"physical\", \"special\", \"status\", got \"magic\""));
        CHECK(lists(in("moves/parseErrors.move.json") + "motion.spin: unknown key"));
        CHECK(lists(in("moves/parseErrors.move.json") + "pp: unknown key"));
        CHECK(lists(in("moves/noMotion.move.json") + "motion: required key is missing"));
        CHECK(lists(in("species/missingMove.species.json") + "moves[1]: unknown Move 'splash'"));
        CHECK(lists(in("species/fiveMoves.species.json") + "moves: needs 1 to 4 moves (got 5)"));
        CHECK(lists(in("species/noMoves.species.json") + "moves: required key is missing"));
    }

    TEST_CASE("a registry the caller passes reads motions the built-in one doesn't know")
    {
        MotionRegistry motions = MotionRegistry::withBuiltinMotions();
        motions.add<BlinkMotion>(
            "blink",
            [](JsonReader &in)
            {
                BlinkMotion m;
                m.distance = in.required<float>("distance");
                return m;
            },
            [](const BlinkMotion &m, MotionCheck &check) { check.expect(m.distance > 0.f, "distance", "must be > 0"); });

        const auto assets = TestAssets::makeAssets({"creatures", "custom_motion"}, StepRegistry::withBuiltinSteps(),
                                                   ItemEffectRegistry::withBuiltinEffects(), motions);
        const MoveMetadata *blink = assets->find<MoveMetadata>("blink_strike");
        REQUIRE(blink != nullptr);
        CHECK(blink->motion->type == "blink");
        CHECK(as<BlinkMotion>(blink->motion).distance == 4.f);
        CHECK(as<DashMotion>(assets->find<MoveMetadata>("tackle")->motion).range == 3.f); // the built-ins stay

        CHECK(loadError({"creatures", "custom_motion"}).find("motion.type: unknown motion type 'blink'") !=
              std::string::npos);
    }
}

} // namespace pokemon_rpg
