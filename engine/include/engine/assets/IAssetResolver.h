#pragma once
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace engine
{
// ---------------------------------------------------------------------------
// IAssetResolver — turns an asset reference from content into a file path.
//
// A reference is "assets://<path>" or a plain path; both name <path> under
// the asset root. Backslashes are read as separators, so content written on
// Windows resolves the same everywhere. An absolute path is returned as is.
// ---------------------------------------------------------------------------
class IAssetResolver
{
public:
    virtual ~IAssetResolver() = default;
    virtual std::filesystem::path resolve(std::string_view reference) const = 0;

    // Why `reference` can't be used as content, or nullopt if it can: it must
    // stay inside the asset root (no ".." out of it, no absolute path
    // elsewhere) and name an existing file.
    virtual std::optional<std::string> check(std::string_view reference) const = 0;

    // resolve(reference) for a parser: throws std::runtime_error ("<what>
    // <problem>") when check() finds a problem, which AssetDatabase::finalize
    // lists as a content error of that entry.
    std::filesystem::path resolveChecked(std::string_view reference, std::string_view what) const
    {
        if (std::optional<std::string> problem = check(reference))
            throw std::runtime_error(std::string(what) + " " + *problem);
        return resolve(reference);
    }
};

} // namespace engine
