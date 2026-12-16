#pragma once
#include <filesystem>
#include <string_view>
#include "engine/assets/IAssetResolver.h"

namespace engine
{
// ---------------------------------------------------------------------------
// FileSystemAssetResolver — resolves references under one root folder
// (EngineConfig::assetRoot). An empty root leaves relative references
// relative and check() accepts everything (tests that never touch files).
// ---------------------------------------------------------------------------
class FileSystemAssetResolver final : public IAssetResolver
{
public:
    static constexpr std::string_view kScheme = "assets://";

    explicit FileSystemAssetResolver(std::filesystem::path root);

    std::filesystem::path resolve(std::string_view reference) const override;
    std::optional<std::string> check(std::string_view reference) const override;
    const std::filesystem::path &root() const { return root_; }

private:
    std::filesystem::path root_;
};

} // namespace engine
