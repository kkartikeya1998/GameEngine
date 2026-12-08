// Tests for MapCatalog (game/world/MapCatalog.h) on tests/game/fixtures/catalog/:
// a_map (id 1), b_metadata (ids only nested), c_broken (malformed after id 3),
// d_duplicate (id 1 again), e_string_id ("5"), f_late_id (id 6 after a nested
// id 99), g_array (top level is an array), h_broken_early (malformed before
// id 11), notes.txt (not .json).
#include <doctest/doctest.h>

#include "TestAssets.h"
#include "game/world/MapCatalog.h"

TEST_SUITE("MapCatalog")
{
    TEST_CASE("only top-level integer ids in .json files are maps")
    {
        MapCatalog catalog(TestAssets::fixture("catalog"));
        CHECK(catalog.size() == 3); // ids 1, 3 and 6
        REQUIRE(catalog.find(6) != nullptr);
        CHECK(catalog.find(6)->filename() == "f_late_id.json");

        CHECK(catalog.find(7) == nullptr);  // nested in metadata
        CHECK(catalog.find(99) == nullptr); // nested in a map
        CHECK(catalog.find(5) == nullptr);  // string id
        CHECK(catalog.find(9) == nullptr);  // array at top level
        CHECK(catalog.find(10) == nullptr); // not .json
    }

    TEST_CASE("malformed JSON is skipped only if the error comes before the id")
    {
        MapCatalog catalog(TestAssets::fixture("catalog"));
        CHECK(catalog.find(11) == nullptr); // logged and skipped
        // The scan stops at the id, so a later error is MapParser's to report when the map loads.
        REQUIRE(catalog.find(3) != nullptr);
        CHECK(catalog.find(3)->filename() == "c_broken.json");
    }

    TEST_CASE("a duplicate id keeps the first file by name")
    {
        MapCatalog catalog(TestAssets::fixture("catalog"));
        REQUIRE(catalog.find(1) != nullptr);
        CHECK(catalog.find(1)->filename() == "a_map.json");
    }

    TEST_CASE("the map fixtures are all found by id")
    {
        MapCatalog catalog(TestAssets::fixture("maps"));
        for (int id : {900, 901, 902, 903, 904, 905, 906, 907, 908, 909, 912, 913})
        {
            CAPTURE(id);
            CHECK(catalog.find(id) != nullptr);
        }
        CHECK(catalog.find(914) != nullptr); // malformed.json: broken after its id
    }
}
