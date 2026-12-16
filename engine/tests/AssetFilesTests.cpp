// Tests for findAssetFiles (engine/assets/AssetFiles.h): ids from paths, the
// suffix filter and '_' drafts (D42).
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "TempFolder.h"
#include "engine/assets/AssetFiles.h"

namespace engine
{
TEST_SUITE("AssetFiles")
{
    TEST_CASE("ids are paths without the suffix, in order")
    {
        TempFolder folder("asset_files_ids");
        folder.write("props/tree.prefab.json", "{}");
        folder.write("props/big/oak.prefab.json", "{}");
        folder.write("fox.prefab.json", "{}");
        folder.write("fox.anim.json", "{}");     // another kind
        folder.write("props/notes.txt", "");     // not an asset
        folder.write(".prefab.json", "{}");      // no name, so no id

        const std::vector<AssetFile> files = findAssetFiles(folder.path(), ".prefab.json");
        REQUIRE(files.size() == 3);
        CHECK(files[0].id == "fox");
        CHECK(files[1].id == "props/big/oak");
        CHECK(files[2].id == "props/tree");
        CHECK(files[2].path == folder.path() / "props" / "tree.prefab.json");
    }

    TEST_CASE("files and folders starting with '_' are skipped")
    {
        TempFolder folder("asset_files_drafts");
        folder.write("_draft.prefab.json", "{}");
        folder.write("_drafts/deep/tree.prefab.json", "{}");
        folder.write("props/_old.prefab.json", "{}");
        folder.write("props/tree_1.prefab.json", "{}");

        const std::vector<AssetFile> files = findAssetFiles(folder.path(), ".prefab.json");
        REQUIRE(files.size() == 1);
        CHECK(files[0].id == "props/tree_1");
    }

    TEST_CASE("a missing folder has no files")
    {
        TempFolder folder("asset_files_missing");
        CHECK(findAssetFiles(folder.path() / "nowhere", ".prefab.json").empty());
    }
}

} // namespace engine
