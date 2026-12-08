// Tests for MapCatalog (game/world/MapCatalog.h): map id -> file, from the
// list the content manifest gives (S20; no folder scan).
#include <doctest/doctest.h>

#include "game/world/MapCatalog.h"

TEST_SUITE("MapCatalog")
{
    TEST_CASE("finds each listed map by id, and nothing else")
    {
        MapCatalog catalog({MapRef{1, "maps/a.json"}, MapRef{2, "maps/b.json"}});
        CHECK(catalog.size() == 2);
        REQUIRE(catalog.find(2) != nullptr);
        CHECK(*catalog.find(2) == std::filesystem::path("maps/b.json"));
        CHECK(catalog.find(3) == nullptr);
    }

    TEST_CASE("a repeated id keeps the first entry")
    {
        MapCatalog catalog({MapRef{1, "first.json"}, MapRef{1, "second.json"}});
        CHECK(catalog.size() == 1);
        REQUIRE(catalog.find(1) != nullptr);
        CHECK(*catalog.find(1) == std::filesystem::path("first.json"));
    }
}
