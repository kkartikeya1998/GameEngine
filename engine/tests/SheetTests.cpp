// Tests for Sheet (engine/assets/metadata/Sheet.h) and the one-file-per-asset
// kinds of AssetDatabase (registerFiles, loadFolder) that load it.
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
    // An asset root with one image, and a database that resolves under it.
    struct Fixture
    {
        explicit Fixture(const std::string &name) : root("sheets_" + name), assets(config())
        {
            root.write("textures/props.png", "x");
        }

        EngineConfig config() const
        {
            EngineConfig config;
            config.tileSize = 128;
            config.assetRoot = root.path();
            return config;
        }

        // Loads the root and finalizes; the exception's message, or "".
        std::string finalizeError()
        {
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

        // "<file>: <message>" as a line of the exception.
        std::string line(const std::string &file, const std::string &message) const
        {
            return "\n  " + (root.path() / file).generic_string() + ": " + message;
        }

        TempFolder root;
        AssetDatabase assets;
    };
}

TEST_SUITE("Sheet")
{
    TEST_CASE("a sheet is found by its path, with its image resolved and its scale computed")
    {
        Fixture f("valid");
        f.root.write("sheets/nature/props.sheet.json", R"({
            "image": "assets://textures/props.png", "pixelsPerTile": 256,
            "frames": {"tree": [1, 2, 30, 40], "bush": [5, 6, 7, 8]}
        })");
        CHECK(f.finalizeError() == "");
        const Sheet *sheet = f.assets.find<Sheet>("nature/props");
        REQUIRE(sheet != nullptr);
        CHECK(sheet->imagePath == (f.root.path() / "textures/props.png").lexically_normal().generic_string());
        CHECK(sheet->pixelsPerTile == 256);
        CHECK(sheet->scale == 0.5f);
        REQUIRE(sheet->frames.size() == 2);
        CHECK(sheet->frames.at("tree") == IntRect{{1, 2}, {30, 40}});
        CHECK(f.assets.sectionName<Sheet>() == "Sheet");
    }

    TEST_CASE("every problem of every sheet is listed with its file and path")
    {
        Fixture f("errors");
        f.root.write("sheets/a.sheet.json", R"({"image": "assets://textures/props.png", "pixelsPerTile": 0,
                                               "frames": {"flat": [0, 0, 5, 0]}})");
        f.root.write("sheets/b.sheet.json", R"({"imag": "x", "pixelsPerTile": 1, "frames": {"bad": [1, 2]}})");
        f.root.write("sheets/c.sheet.json", R"({"image": "assets://textures/gone.png", "pixelsPerTile": 1,
                                               "frames": {}})");
        f.root.write("sheets/d.sheet.json", "{ nope");
        const std::string error = f.finalizeError();

        CHECK(error.find(f.line("sheets/a.sheet.json", "pixelsPerTile: must be > 0")) != std::string::npos);
        CHECK(error.find(f.line("sheets/a.sheet.json", "frames.flat: x and y must be >= 0, w and h > 0")) !=
              std::string::npos);
        CHECK(error.find(f.line("sheets/b.sheet.json", "image: required key is missing")) != std::string::npos);
        CHECK(error.find(f.line("sheets/b.sheet.json", "frames.bad: expected [x, y, w, h], got an array of 2")) !=
              std::string::npos);
        CHECK(error.find(f.line("sheets/b.sheet.json", "imag: unknown key")) != std::string::npos);
        CHECK(error.find(f.line("sheets/c.sheet.json", "image: names a missing file")) != std::string::npos);
        CHECK(error.find(f.line("sheets/d.sheet.json", "")) != std::string::npos);
        CHECK(std::count(error.begin(), error.end(), '\n') == 7); // one line each
    }

    TEST_CASE("a file kind's read gets the id, and its validator checks values and references")
    {
        struct Note
        {
            std::string id;
            std::string sheet;
        };
        Fixture f("validator");
        f.assets.registerFiles<Note>(
            "Note", "notes", ".note.json",
            [](JsonReader &in, const std::string &id) { return Note{id, in.required<std::string>("sheet")}; },
            [](const Note &note, ValidationContext &ctx)
            {
                (void)ctx.require<Sheet>(note.sheet, "sheet"); // the handle isn't stored
                if (note.id != "a/good")
                    ctx.errorAt("sheet", "checked " + note.id);
            });
        f.root.write("sheets/props.sheet.json", R"({"image": "assets://textures/props.png", "pixelsPerTile": 1,
                                                    "frames": {}})");
        f.root.write("notes/a/good.note.json", R"({"sheet": "props"})");
        f.root.write("notes/bad.note.json", R"({"sheet": "prosp"})");
        f.root.write("notes/unread.note.json", R"({})"); // not validated: it didn't parse
        CHECK(f.finalizeError() == "AssetDatabase: 3 content errors:" +
                                       f.line("notes/unread.note.json", "sheet: required key is missing") +
                                       f.line("notes/bad.note.json", "sheet: unknown Sheet 'prosp'") +
                                       f.line("notes/bad.note.json", "sheet: checked bad"));
    }

    TEST_CASE("a root without a sheets folder has no sheets")
    {
        Fixture f("none");
        CHECK(f.finalizeError() == "");
        CHECK(f.assets.repository<Sheet>().size() == 0);
    }
}

} // namespace engine
