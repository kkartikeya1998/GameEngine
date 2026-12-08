#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "engine/resources/ResourceHandles.h"

class IAssetResolver;
namespace sf { class Texture; class Font; }

// ---------------------------------------------------------------------------
// ResourceCache — loads each texture and font file once and owns it.
//
// texture()/font() take an asset reference ("assets://x", a path under the
// asset root, or an absolute path, see IAssetResolver) and return a handle.
// The first request for a file reads it and logs one INFO line
// ("ResourceCache: loaded texture <path>"). Later requests, by the same
// reference or another one that resolves to the same file, return the same
// handle without touching the disk.
//
// A file that fails to load is not retried: its reference maps to a shared
// placeholder (a magenta/black checkerboard texture, or an empty font that
// draws nothing) and one ERROR is logged per file. Content is never fatal
// here; a caller that needs a real resource checks isPlaceholder().
//
// Owned by Application (declared after the asset database whose resolver it
// uses, before the renderer and the states that hold its handles), exposed to
// states as EngineServices::resources. Not thread-safe: main thread only.
// ---------------------------------------------------------------------------
class ResourceCache
{
public:
    // resolver must outlive the cache (Application: assets_ is declared first).
    explicit ResourceCache(const IAssetResolver &resolver);
    ~ResourceCache();

    ResourceCache(const ResourceCache &) = delete;
    ResourceCache &operator=(const ResourceCache &) = delete;

    TextureHandle texture(std::string_view reference);
    FontHandle font(std::string_view reference);

    // The resource behind a handle from this cache. Asserts on an invalid
    // handle. References stay valid for the cache's lifetime.
    const sf::Texture &get(TextureHandle handle) const;
    const sf::Font &get(FontHandle handle) const;

    bool isPlaceholder(TextureHandle handle) const { return handle.valid() && handle == placeholderTexture_; }
    bool isPlaceholder(FontHandle handle) const { return handle.valid() && handle == placeholderFont_; }

    // Files read from disk so far, failed reads included. Each file counts
    // once however often it is requested.
    std::size_t fileLoads() const { return fileLoads_; }

private:
    struct StringHash
    {
        using is_transparent = void;
        std::size_t operator()(std::string_view s) const { return std::hash<std::string_view>{}(s); }
    };
    template <typename Handle>
    using HandleMap = std::unordered_map<std::string, Handle, StringHash, std::equal_to<>>;

    const IAssetResolver &resolver_; // owned by the AssetDatabase, which Application declares before the cache

    // Slot i holds handle id i + 1. unique_ptr keeps addresses stable.
    std::vector<std::unique_ptr<sf::Texture>> textures_;
    std::vector<std::unique_ptr<sf::Font>> fonts_;

    // Reference as given → handle (the per-frame lookup), and resolved
    // file path → handle (so two spellings of one file share a slot).
    HandleMap<TextureHandle> texturesByReference_;
    HandleMap<TextureHandle> texturesByPath_;
    HandleMap<FontHandle> fontsByReference_;
    HandleMap<FontHandle> fontsByPath_;

    TextureHandle placeholderTexture_;
    FontHandle placeholderFont_;
    std::size_t fileLoads_ = 0;

    TextureHandle loadTexture(const std::string &path);
    FontHandle loadFont(const std::string &path);
    TextureHandle placeholderTexture();
    FontHandle placeholderFont();
};
