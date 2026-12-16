// Tests for JsonReader (engine/assets/JsonReader.h): strict reads that report
// every problem of an object as "<path>: <message>" in one pass.
#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "engine/assets/JsonReader.h"

namespace engine
{
namespace
{
    using Errors = std::vector<std::string>;
    using nlohmann::json;

    enum class Terrain
    {
        Ground,
        Wall
    };
    constexpr auto readTerrain = [](JsonReader &in)
    { return in.oneOf<Terrain>("terrain", {{"ground", Terrain::Ground}, {"wall", Terrain::Wall}}, Terrain::Ground); };
}

TEST_SUITE("JsonReader")
{
    TEST_CASE("reads every supported type without errors")
    {
        const json value = json::parse(R"({
            "count": 3, "speed": 2, "name": "fox", "solid": true, "modes": ["walk", "swim"],
            "size": [1.5, 2], "frame": [10, 20, 30, 40], "terrain": "wall"
        })");
        Errors errors;
        JsonReader in(value, "components.thing", errors);

        CHECK(in.required<int>("count") == 3);
        CHECK(in.required<float>("speed") == 2.f); // an integer is a valid float
        CHECK(in.required<std::string>("name") == "fox");
        CHECK(in.required<bool>("solid"));
        CHECK(in.required<std::vector<std::string>>("modes") == std::vector<std::string>{"walk", "swim"});
        CHECK(in.vec2("size") == Vec2f{1.5f, 2.f});
        CHECK(in.rect<int>("frame") == IntRect{{10, 20}, {30, 40}});
        CHECK(readTerrain(in) == Terrain::Wall);
        in.finish();

        CHECK(in.ok());
        CHECK(errors.empty());
    }

    TEST_CASE("absent optional keys give their defaults")
    {
        const json value = json::object();
        Errors errors;
        JsonReader in(value, "p", errors);

        CHECK(in.optional("scale", 1.5f) == 1.5f);
        CHECK(in.optional<std::string>("name", "none") == "none");
        CHECK(in.vec2("offset", Vec2f{1.f, 2.f}) == Vec2f{1.f, 2.f});
        CHECK(in.rect("frame", FloatRect{{1.f, 2.f}, {3.f, 4.f}}) == FloatRect{{1.f, 2.f}, {3.f, 4.f}});
        CHECK(readTerrain(in) == Terrain::Ground);
        in.finish();
        CHECK(errors.empty());
    }

    TEST_CASE("an unknown key is an error with its path")
    {
        const json value = {{"sizee", 1}};
        Errors errors;
        JsonReader in(value, "components.collider", errors);
        in.optional("size", 0);
        in.finish();
        CHECK_FALSE(in.ok());
        CHECK(errors == Errors{"components.collider.sizee: unknown key"});
    }

    TEST_CASE("a missing required key is an error with its path")
    {
        const json value = json::object();
        Errors errors;
        JsonReader in(value, "components.collider", errors);
        in.vec2("size");
        in.finish();
        CHECK(errors == Errors{"components.collider.size: required key is missing"});
    }

    TEST_CASE("the root of a file has no path prefix")
    {
        const json value = json::object();
        Errors errors;
        JsonReader in(value, "", errors);
        in.required<int>("size");
        CHECK(errors == Errors{"size: required key is missing"});
    }

    TEST_CASE("a wrong type is an error, with no silent conversion")
    {
        const json value = json::parse(R"({
            "int": 1.5, "number": true, "bool": 1, "string": 7, "array": {}, "null": null
        })");
        Errors errors;
        JsonReader in(value, "p", errors);
        in.required<int>("int");
        in.required<float>("number");
        in.required<bool>("bool");
        in.required<std::string>("string");
        in.required<std::vector<int>>("array");
        CHECK(in.optional("null", 4) == 4); // an optional key must still have the right type
        in.finish();
        CHECK(errors == Errors{"p.int: expected an integer, got 1.5",
                               "p.number: expected a number, got true",
                               "p.bool: expected true or false, got 1",
                               "p.string: expected a string, got 7",
                               "p.array: expected an array, got an object",
                               "p.null: expected an integer, got null"});
    }

    TEST_CASE("a number that doesn't fit its type is an error")
    {
        const json value = json::parse(R"({"unsigned": -1, "byte": 256, "float": 1e300})");
        Errors errors;
        JsonReader in(value, "p", errors);
        in.required<unsigned>("unsigned");
        in.required<std::uint8_t>("byte");
        in.required<float>("float");
        CHECK(errors == Errors{"p.unsigned: -1 is out of range",
                               "p.byte: 256 is out of range",
                               "p.float: 1e+300 is out of range"});
    }

    TEST_CASE("vectors and rectangles need the right length and element type")
    {
        const json value = json::parse(R"({"offset": [1], "size": [1, "a"], "frame": [1, 2, 3]})");
        Errors errors;
        JsonReader in(value, "p", errors);
        in.vec2("offset");
        in.vec2("size");
        in.rect("frame");
        CHECK(errors == Errors{"p.offset: expected [x, y], got an array of 1",
                               "p.size[1]: expected a number, got \"a\"",
                               "p.frame: expected [x, y, w, h], got an array of 3"});
    }

    TEST_CASE("numbers reads an array of a given number of numbers")
    {
        const json value = json::parse(R"({"two": [1, 2], "three": [1, 2.5, 3], "four": [1, 2, 3, 4],
                                           "one": [1], "bad": [1, "a"], "object": {}})");
        Errors errors;
        JsonReader in(value, "p", errors);
        CHECK(in.numbers("two", 2, 3) == std::vector<float>{1.f, 2.f});
        CHECK(in.numbers("three", 2, 3) == std::vector<float>{1.f, 2.5f, 3.f});
        CHECK(in.numbers<int>("four", 4, 4) == std::vector<int>{1, 2, 3, 4});
        CHECK(in.numbers("one", 2, 3).empty());
        CHECK(in.numbers("bad", 2, 3).empty());
        CHECK(in.numbers("object", 2, 5).empty());
        CHECK(in.numbers("absent", 2, 3, std::vector<float>{7.f, 8.f}) == std::vector<float>{7.f, 8.f});
        CHECK(in.numbers("missing", 2, 2).empty());
        CHECK(errors == Errors{"p.one: expected 2 or 3 numbers, got an array of 1",
                               "p.bad[1]: expected a number, got \"a\"",
                               "p.object: expected 2 to 5 numbers, got an object",
                               "p.missing: required key is missing"});
    }

    TEST_CASE("a range is [min, max], with both ends included")
    {
        const json value = json::parse(R"({"level": [3, 7], "one": [4, 4], "float": [0.5, 2]})");
        Errors errors;
        JsonReader in(value, "p", errors);
        CHECK(in.range<int>("level") == Range<int>{3, 7});
        CHECK(in.range<int>("one", {1, 2}) == Range<int>{4, 4});
        CHECK(in.range<float>("float") == Range<float>{0.5f, 2.f});
        CHECK(in.range<int>("missing", {5, 5}) == Range<int>{5, 5});
        in.finish();
        CHECK(errors.empty());
    }

    TEST_CASE("a range that isn't two numbers in order is an error")
    {
        const json value = json::parse(R"({"number": 5, "long": [1, 2, 3], "type": [1, 2.5], "order": [7, 3]})");
        Errors errors;
        JsonReader in(value, "p", errors);
        in.range<int>("number");
        in.range<int>("long");
        in.range<int>("type");
        CHECK(in.range<int>("order", {5, 5}) == Range<int>{5, 5});
        in.range<int>("missing");
        CHECK(errors == Errors{"p.number: expected [min, max], got 5",
                               "p.long: expected [min, max], got an array of 3",
                               "p.type[1]: expected an integer, got 2.5",
                               "p.order: min is above max",
                               "p.missing: required key is missing"});
    }

    TEST_CASE("an array of vectors reports each bad element")
    {
        const json value = json::parse(R"({"tiles": [[1, 2], [3, 4]], "bad": [[1, 2], [3], 4]})");
        Errors errors;
        JsonReader in(value, "p", errors);
        CHECK(in.required<std::vector<Vec2i>>("tiles") == std::vector<Vec2i>{{1, 2}, {3, 4}});
        in.required<std::vector<Vec2i>>("bad");
        CHECK(errors == Errors{"p.bad[1]: expected [x, y], got an array of 1",
                               "p.bad[2]: expected [x, y], got 4"});
    }

    TEST_CASE("an unknown choice lists the valid ones")
    {
        const json value = {{"terrain", "lava"}};
        Errors errors;
        JsonReader in(value, "p", errors);
        readTerrain(in);
        CHECK(errors == Errors{"p.terrain: expected one of \"ground\", \"wall\", got \"lava\""});
    }

    TEST_CASE("several errors are reported in one pass")
    {
        const json value = json::parse(R"({"speed": "fast", "modes": [1, "walk", 2], "extra": 0})");
        Errors errors;
        JsonReader in(value, "p", errors);
        in.required<float>("speed");
        in.required<int>("count");
        in.required<std::vector<std::string>>("modes");
        in.finish();
        CHECK(errors == Errors{"p.speed: expected a number, got \"fast\"",
                               "p.count: required key is missing",
                               "p.modes[0]: expected a string, got 1",
                               "p.modes[2]: expected a string, got 2",
                               "p.extra: unknown key"});
    }

    TEST_CASE("a value that isn't an object is one error, not one per key")
    {
        const json value = 5;
        Errors errors;
        JsonReader in(value, "components.collider", errors);
        in.required<int>("a");
        in.vec2("b");
        in.finish();
        CHECK(errors == Errors{"components.collider: expected an object, got 5"});
    }

    TEST_CASE("object gives the nested object, or reports why it can't")
    {
        const json value = json::parse(R"({"components": {"a": 1}, "frames": 3})");
        Errors errors;
        JsonReader in(value, "", errors);
        const json *components = in.object("components");
        REQUIRE(components != nullptr);
        CHECK(components->size() == 1);
        CHECK(in.object("frames") == nullptr);
        CHECK(in.object("tiles") == nullptr);
        in.finish();
        CHECK(errors == Errors{"frames: expected an object, got 3", "tiles: required key is missing"});
    }

    TEST_CASE("missing keys can be allowed, which still isn't ok()")
    {
        const json value = {{"speed", "fast"}};
        Errors errors;
        JsonReader in(value, "p", errors, JsonReader::MissingKeys::Allow);
        in.required<int>("health");
        CHECK(errors.empty());
        CHECK_FALSE(in.ok());
        in.required<int>("speed");
        CHECK(errors == Errors{"p.speed: expected an integer, got \"fast\""});
    }

    TEST_CASE("a child reader reports with the full path and makes its parent not ok")
    {
        const json value = json::parse(R"({"frames": {"b": [1, 2, 3, 4], "a": 5}})");
        Errors errors;
        JsonReader in(value, "sheet", errors);
        {
            JsonReader frames = in.child("frames");
            CHECK(frames.keys() == std::vector<std::string>{"a", "b"});
            for (const std::string &name : frames.keys())
                frames.rect<int>(name);
            frames.finish();
            CHECK_FALSE(frames.ok());
        }
        CHECK_FALSE(in.ok());
        JsonReader missing = in.child("clips");
        CHECK_FALSE(missing.ok());
        CHECK(missing.keys().empty());
        missing.required<int>("x"); // not reported: the object itself is missing
        in.finish();
        CHECK(errors == Errors{"sheet.frames.a: expected [x, y, w, h], got 5",
                               "sheet.clips: required key is missing"});
    }

    TEST_CASE("an allowed missing key in a child makes its parent not ok")
    {
        const json value = {{"inner", json::object()}};
        Errors errors;
        JsonReader in(value, "p", errors, JsonReader::MissingKeys::Allow);
        JsonReader inner = in.child("inner");
        inner.required<int>("x");
        CHECK_FALSE(in.ok());
        CHECK(errors.empty());
    }

    TEST_CASE("forEachObject reads each object of an array and reports the rest")
    {
        const json value = json::parse(R"({"steps": [{"n": 1}, 5, {"n": "x", "m": 0}], "flat": {}})");
        Errors errors;
        JsonReader in(value, "p", errors);
        std::vector<int> numbers;
        in.forEachObject("steps",
                         [&](JsonReader &step)
                         {
                             const int n = step.required<int>("n");
                             step.finish();
                             if (step.ok())
                                 numbers.push_back(n);
                         });
        CHECK(numbers == std::vector<int>{1});
        const auto unused = [](JsonReader &) { FAIL("nothing to read"); };
        in.forEachObject("flat", unused);
        in.forEachObject("gone", unused);
        in.finish();
        CHECK_FALSE(in.ok());
        CHECK(errors == Errors{"p.steps[1]: expected an object, got 5", "p.steps[2].n: expected an integer, got \"x\"",
                               "p.steps[2].m: unknown key", "p.flat: expected an array, got an object",
                               "p.gone: required key is missing"});
    }

    TEST_CASE("contains tells whether a key is there, without making it known")
    {
        const json value = {{"a", nullptr}};
        Errors errors;
        JsonReader in(value, "", errors);
        CHECK(in.contains("a"));
        CHECK_FALSE(in.contains("b"));
        in.finish();
        CHECK(errors == Errors{"a: unknown key"});
    }

    TEST_CASE("ok() ignores errors that were in the list before")
    {
        const json value = json::object();
        Errors errors{"earlier"};
        JsonReader in(value, "p", errors);
        in.finish();
        CHECK(in.ok());
    }
}

} // namespace engine
