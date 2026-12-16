#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace engine
{
// One content file and the id its place in the folder gives it.
struct AssetFile
{
    std::string id; // "props/tree_medium"
    std::filesystem::path path;
};

// ---------------------------------------------------------------------------
// findAssetFiles — every file under `folder` whose name ends with `suffix`
// (e.g. ".prefab.json"), in id order (D42).
//
// The id is the path under `folder` without the suffix, with '/' separators.
// A file or folder whose name starts with '_' is skipped, for drafts. A folder
// that doesn't exist has no files.
// ---------------------------------------------------------------------------
std::vector<AssetFile> findAssetFiles(const std::filesystem::path &folder, std::string_view suffix);

} // namespace engine
