#pragma once
#include <filesystem>
#include <string_view>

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
};
