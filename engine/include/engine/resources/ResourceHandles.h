#pragma once

#include <cstdint>

namespace engine
{
// ---------------------------------------------------------------------------
// Handles to resources owned by ResourceCache. A handle is an index into the
// cache's slots plus one, so a default-constructed handle (id 0) names
// nothing. Handles are plain values: cheap to copy, compare and hash, and the
// id fits a draw command's sort key (S26). A handle is only meaningful for the
// cache that returned it, which keeps every slot until it is destroyed.
// ---------------------------------------------------------------------------
struct TextureHandle
{
    std::uint32_t id = 0;

    bool valid() const { return id != 0; }
    friend bool operator==(TextureHandle, TextureHandle) = default;
};

struct FontHandle
{
    std::uint32_t id = 0;

    bool valid() const { return id != 0; }
    friend bool operator==(FontHandle, FontHandle) = default;
};

} // namespace engine
