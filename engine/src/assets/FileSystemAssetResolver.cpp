#include "engine/assets/FileSystemAssetResolver.h"

#include <algorithm>
#include <string>
#include <utility>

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
