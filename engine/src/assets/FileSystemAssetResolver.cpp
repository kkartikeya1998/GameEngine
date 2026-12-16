#include "engine/assets/FileSystemAssetResolver.h"

#include <algorithm>
#include <format>
#include <string>
#include <utility>

namespace engine
{
FileSystemAssetResolver::FileSystemAssetResolver(std::filesystem::path root)
    : root_(root.empty() ? std::move(root) : root.lexically_normal())
{
}

std::filesystem::path FileSystemAssetResolver::resolve(std::string_view reference) const
{
    if (reference.starts_with(kScheme))
        reference.remove_prefix(kScheme.size());
    std::string normalized(reference);
    std::replace(normalized.begin(), normalized.end(), '\\', '/');

    const std::filesystem::path path(normalized);
    if (path.is_absolute() || root_.empty())
        return path.lexically_normal();
    return (root_ / path).lexically_normal();
}

std::optional<std::string> FileSystemAssetResolver::check(std::string_view reference) const
{
    if (root_.empty())
        return std::nullopt;
    const std::filesystem::path path = resolve(reference);
    // Inside the root: the path relative to it doesn't start with "..". A
    // path on another drive has no relative form (empty).
    const std::filesystem::path relative = path.lexically_relative(root_);
    if (relative.empty() || *relative.begin() == "..")
        return std::format("'{}' leaves the asset root", reference);
    if (!std::filesystem::is_regular_file(path))
        return std::format("names a missing file: {}", path.generic_string());
    return std::nullopt;
}

} // namespace engine
