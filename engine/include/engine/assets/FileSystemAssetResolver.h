#pragma once
#include <filesystem>
#include <string_view>
#include "engine/assets/IAssetResolver.h"

// ---------------------------------------------------------------------------
// FileSystemAssetResolver — resolves references under one root folder
// (EngineConfig::assetRoot). An empty root leaves relative references
// relative (tests that never touch files). Doesn't check that files exist.
// ---------------------------------------------------------------------------
class FileSystemAssetResolver final : public IAssetResolver
{
public:
    static constexpr std::string_view kScheme = "assets://";

    explicit FileSystemAssetResolver(std::filesystem::path root);

    std::filesystem::path resolve(std::string_view reference) const override;
    const std::filesystem::path &root() const { return root_; }

private:
    std::filesystem::path root_;
};
