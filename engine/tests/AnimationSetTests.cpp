// Tests for AnimationSet (engine/assets/metadata/AnimationSet.h): its two
// layouts, copies and errors, loaded through AssetDatabase::loadFolder.
#include <doctest/doctest.h>

#include <algorithm>
#include <string>

#include "TempFolder.h"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/core/EngineConfig.h"
#include "engine/utility/EngineExceptions.h"

namespace engine
{
namespace
{
    // An asset root with the image "hero.png" and a database of 128 px tiles.
    struct Fixture
    {
        explicit Fixture(const std::string &name) : root("animation_sets_" + name), assets(config())
        {
            root.write("hero.png", "x");
        }

        EngineConfig config() const
        {
            EngineConfig config;
            config.tileSize = 128;
            config.assetRoot = root.path();
            return config;
        }

        // Loads the set "hero" with these clips; the exception's message, or "".
        std::string load(const std::string &clips)
        {
            root.write("animations/hero.anim.json", R"({"pixelsPerTile": 64, "clips": )" + clips + "}");
            assets.loadFolder(root.path(), JsonMetadataSource{});
            try
            {
                assets.finalize();
            }
            catch (const AssetLoadException &e)
            {
                return e.what();
            }
            return "";
        }

        // "<file>: <message>" as a whole line of load()'s result.
        std::string line(const std::string &message) const
        {
            return "\n  " + (root.path() / "animations/hero.anim.json").generic_string() + ": " + message;
        }

        TempFolder root;
        AssetDatabase assets;
    };

    long errorCount(const std::string &message) { return std::count(message.begin(), message.end(), '\n'); }
}

TEST_SUITE("AnimationSet")
{
    TEST_CASE("rows8 has one row per direction, clockwise from down")
    {
        Fixture f("rows8");
        REQUIRE(f.load(R"({"walk": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8",
                                    "durations": [6, 30, 60], "loop": false}})") == "");
        const AnimationSet *set = f.assets.find<AnimationSet>("hero");
        REQUIRE(set != nullptr);
        CHECK(set->pixelsPerTile == 64);
        CHECK(set->scale == 2.f);

        const AnimationSet::Clip &walk = set->clips.at("walk");
        CHECK(walk.imagePath == (f.root.path() / "hero.png").lexically_normal().generic_string());
        CHECK_FALSE(walk.loop);
        CHECK(walk.frameCount() == 3);
        CHECK(walk.duration(0) == doctest::Approx(0.1f));
        CHECK(walk.duration(2) == doctest::Approx(1.f));

        const Direction clockwise[] = {Direction::DOWN, Direction::DOWN_RIGHT, Direction::RIGHT, Direction::UP_RIGHT,
                                       Direction::UP,   Direction::UP_LEFT,    Direction::LEFT,  Direction::DOWN_LEFT};
        for (int row = 0; row < 8; ++row)
            CHECK(walk.frameRect(clockwise[row], 1) == IntRect{{10, row * 20}, {10, 20}});
        CHECK(walk.frameRect(Direction::NONE, 1) == walk.frameRect(Direction::DOWN, 1));
        CHECK(walk.frameRect(Direction::DOWN, 9) == walk.frameRect(Direction::DOWN, 2)); // past the end
    }

    TEST_CASE("strips start anywhere in the grid, and a direction without one uses down")
    {
        Fixture f("strips");
        REQUIRE(f.load(R"({"walk": {"image": "assets://hero.png", "frame": [10, 20], "columns": 4,
                                    "strips": {"down": 2, "upRight": 8}, "durations": [6, 6, 6]}})") == "");
        const AnimationSet::Clip &walk = f.assets.find<AnimationSet>("hero")->clips.at("walk");
        CHECK(walk.loop);
        CHECK(walk.frameRect(Direction::DOWN, 0) == IntRect{{20, 0}, {10, 20}});
        CHECK(walk.frameRect(Direction::DOWN, 2) == IntRect{{0, 20}, {10, 20}}); // wraps to the next row
        CHECK(walk.frameRect(Direction::UP_RIGHT, 1) == IntRect{{10, 40}, {10, 20}});
        CHECK(walk.frameRect(Direction::LEFT, 1) == walk.frameRect(Direction::DOWN, 1));
    }

    TEST_CASE("a copy is the same clip played speed times as fast")
    {
        Fixture f("copy");
        // "a" comes before the clip it copies.
        REQUIRE(f.load(R"({"a": {"copy": "walk", "speed": 2}, "b": {"copy": "walk"},
                           "walk": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8",
                                    "durations": [12, 6], "loop": false}})") == "");
        const auto &clips = f.assets.find<AnimationSet>("hero")->clips;
        REQUIRE(clips.size() == 3);
        const AnimationSet::Clip &fast = clips.at("a");
        CHECK(fast.duration(0) == doctest::Approx(0.1f));
        CHECK(fast.duration(1) == doctest::Approx(0.05f));
        CHECK_FALSE(fast.loop);
        CHECK(fast.imagePath == clips.at("walk").imagePath);
        CHECK(fast.frameRect(Direction::UP, 1) == clips.at("walk").frameRect(Direction::UP, 1));
        CHECK(clips.at("b").durations == clips.at("walk").durations);
    }

    TEST_CASE("offset moves every frame and frameOffsets each one - without them a frame is drawn at 0")
    {
        Fixture f("offsets");
        REQUIRE(f.load(R"({"attack": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8",
                                      "durations": [6, 6, 6], "offset": [-2, 21],
                                      "frameOffsets": [[0, 0], [1.5, -3], [0, 4]]},
                           "shift": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8",
                                     "durations": [6], "offset": [0, 7]},
                           "still": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8",
                                     "durations": [6, 6]}})") == "");
        const auto &clips = f.assets.find<AnimationSet>("hero")->clips;
        const AnimationSet::Clip &attack = clips.at("attack");
        CHECK(attack.offset == Vec2f{-2.f, 21.f});
        CHECK(attack.offsetOf(0) == Vec2f{-2.f, 21.f});
        CHECK(attack.offsetOf(1) == Vec2f{-0.5f, 18.f});
        CHECK(attack.offsetOf(2) == Vec2f{-2.f, 25.f});
        CHECK(attack.offsetOf(9) == attack.offsetOf(2)); // past the end
        CHECK(attack.offsetOf(-1) == attack.offsetOf(0));
        CHECK(clips.at("shift").offsetOf(0) == Vec2f{0.f, 7.f});
        CHECK(clips.at("shift").frameOffsets.empty());
        CHECK(clips.at("still").offsetOf(1) == Vec2f{});
    }

    TEST_CASE("frameAt is the frame whose share of the clip's duration contains the progress")
    {
        AnimationSet::Clip clip;
        clip.durations = {0.1f, 0.2f, 0.1f}; // shares [0, 0.25), [0.25, 0.75), [0.75, 1]
        CHECK(clip.startOf(0) == 0.f);
        CHECK(clip.startOf(1) == doctest::Approx(0.25f));
        CHECK(clip.startOf(2) == doctest::Approx(0.75f));
        CHECK(clip.startOf(7) == clip.startOf(2)); // past the end
        CHECK(clip.startOf(-1) == 0.f);

        CHECK(clip.frameAt(0.f) == 0);
        CHECK(clip.frameAt(0.24f) == 0);
        CHECK(clip.frameAt(clip.startOf(1)) == 1); // a boundary starts the next frame
        CHECK(clip.frameAt(0.5f) == 1);
        CHECK(clip.frameAt(0.74f) == 1);
        CHECK(clip.frameAt(clip.startOf(2)) == 2);
        CHECK(clip.frameAt(1.f) == 2); // the end is the last frame
        CHECK(clip.frameAt(-0.5f) == 0); // clamped
        CHECK(clip.frameAt(3.f) == 2);

        AnimationSet::Clip one;
        one.durations = {0.1f};
        CHECK(one.frameAt(0.f) == 0);
        CHECK(one.frameAt(1.f) == 0);
        CHECK(one.startOf(0) == 0.f);
    }

    TEST_CASE("frameAt(startOf(k)) is k for every frame, with uneven ticks")
    {
        AnimationSet::Clip clip;
        for (int ticks : {2, 1, 2, 3, 4, 4, 3, 2, 1, 2})
            clip.durations.push_back(static_cast<float>(ticks) / 60.f);
        for (int frame = 0; frame < clip.frameCount(); ++frame)
        {
            CAPTURE(frame);
            CHECK(clip.frameAt(clip.startOf(frame)) == frame);
        }
        CHECK(clip.frameAt(0.5f) == 5); // 12 of 24 ticks: the start of the sixth frame
    }

    TEST_CASE("a copy keeps its source's offset and frameOffsets")
    {
        Fixture f("copy_offsets");
        REQUIRE(f.load(R"({"walk": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8",
                                    "durations": [12, 6], "offset": [0, -4], "frameOffsets": [[1, 0], [0, 2]]},
                           "run": {"copy": "walk", "speed": 2}})") == "");
        const auto &clips = f.assets.find<AnimationSet>("hero")->clips;
        const AnimationSet::Clip &run = clips.at("run");
        CHECK(run.offset == Vec2f{0.f, -4.f});
        CHECK(run.frameOffsets == clips.at("walk").frameOffsets);
        CHECK(run.offsetOf(1) == Vec2f{0.f, -2.f});
    }

    TEST_CASE("frameOffsets needs one [dx, dy] per frame, and a copy can't give offsets of its own")
    {
        Fixture f("offset_errors");
        const std::string error = f.load(R"({
            "few": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8", "durations": [6, 6, 6],
                    "frameOffsets": [[0, 0], [0, 1]]},
            "many": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8", "durations": [6],
                     "frameOffsets": [[0, 0], [0, 1]]},
            "none": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8", "durations": [6],
                     "frameOffsets": []},
            "bad": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8", "durations": [6, 6],
                    "offset": [1], "frameOffsets": [[0, 0], [0]]},
            "copy": {"copy": "few", "offset": [0, 1]}
        })");
        CHECK(error.find(f.line("clips.few.frameOffsets: needs one offset per frame (3), has 2")) != std::string::npos);
        CHECK(error.find(f.line("clips.many.frameOffsets: needs one offset per frame (1), has 2")) != std::string::npos);
        CHECK(error.find(f.line("clips.none.frameOffsets: needs one offset per frame (1), has 0")) != std::string::npos);
        CHECK(error.find(f.line("clips.bad.offset: expected [x, y], got an array of 1")) != std::string::npos);
        CHECK(error.find(f.line("clips.bad.frameOffsets[1]: expected [x, y], got an array of 1")) != std::string::npos);
        CHECK(error.find(f.line("clips.copy.offset: unknown key")) != std::string::npos);
        CHECK(errorCount(error) == 6);
    }

    TEST_CASE("a copy must name another clip that isn't a copy")
    {
        Fixture f("copy_errors");
        const std::string error = f.load(R"({
            "walk": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8", "durations": [12]},
            "gone": {"copy": "wlak"}, "self": {"copy": "self"}, "run": {"copy": "walk"}, "dash": {"copy": "run"},
            "still": {"copy": "walk", "speed": 0}, "extra": {"copy": "walk", "loop": false},
            "blink": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows8", "durations": [1e-7]},
            "flash": {"copy": "blink", "speed": 3e38}
        })");
        CHECK(error.find(f.line("clips.gone.copy: unknown clip 'wlak'")) != std::string::npos);
        CHECK(error.find(f.line("clips.self.copy: a clip can't copy itself")) != std::string::npos);
        CHECK(error.find(f.line("clips.dash.copy: 'run' is a copy too; name the clip it copies")) != std::string::npos);
        CHECK(error.find(f.line("clips.still.speed: must be > 0")) != std::string::npos);
        CHECK(error.find(f.line("clips.extra.loop: unknown key")) != std::string::npos);
        CHECK(error.find(f.line("clips.flash.speed: is too high")) != std::string::npos); // its frame would last 0 s
        CHECK(errorCount(error) == 6);
    }

    TEST_CASE("every bad value of every clip is listed with its path")
    {
        Fixture f("errors");
        const std::string error = f.load(R"({
            "a": {"image": "assets://gone.png", "frame": [0, 20], "layout": "rows8", "durations": []},
            "b": {"image": "assets://hero.png", "frame": [10, 20], "layout": "rows9", "durations": [1]},
            "c": {"image": "assets://hero.png", "frame": [10, 20], "columns": 0, "strips": {"down": 0, "up": -1},
                  "durations": [4, 0]},
            "d": {"image": "assets://hero.png", "frame": [10, 20], "columns": 2, "strips": {"up": 0, "upright": 0},
                  "durations": [4]}
        })");
        CHECK(error.find(f.line("clips.a.image: names a missing file")) != std::string::npos);
        CHECK(error.find(f.line("clips.a.frame: width and height must be > 0")) != std::string::npos);
        CHECK(error.find(f.line("clips.a.durations: needs at least one frame")) != std::string::npos);
        CHECK(error.find(f.line("clips.b.layout: expected one of \"rows8\"")) != std::string::npos);
        CHECK(error.find(f.line("clips.c.columns: must be > 0")) != std::string::npos);
        CHECK(error.find(f.line("clips.c.strips: every frame index must be >= 0")) != std::string::npos);
        CHECK(error.find(f.line("clips.c.durations: every duration must be > 0")) != std::string::npos);
        CHECK(error.find(f.line("clips.d.strips.down: required key is missing")) != std::string::npos);
        CHECK(error.find(f.line("clips.d.strips.upright: unknown key")) != std::string::npos);
        CHECK(errorCount(error) == 9);
    }
}

} // namespace engine
