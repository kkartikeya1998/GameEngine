#pragma once

#include <bit>
#include <cstdint>

#include "engine/render/DrawCommands.h"
#include "engine/render/RenderLayer.h"

namespace engine
{
// ---------------------------------------------------------------------------
// SortKey — the 64-bit order of a draw command (D36):
//
//   bits 63-62  pass     (DrawPass: world, debug, screen)
//   bits 61-56  layer    (RenderLayer)
//   bits 55-24  z        (float, mapped so unsigned order = float order)
//   bits 23-0   texture  (handle id, 0 = untextured; saturates at 2^24 - 1)
//
// RenderSystem sorts by (key, submission index), so equal keys keep their
// submission order. Within one (pass, layer, z), untextured draws come first,
// then draws grouped by texture.
// ---------------------------------------------------------------------------
namespace SortKey
{
    inline constexpr std::uint32_t kMaxTexture = (1u << 24) - 1;

    // Monotonic float → uint32: a < b ⇔ orderedZ(a) < orderedZ(b) (no NaN).
    // -0 and +0 map to the same value.
    constexpr std::uint32_t orderedZ(float z)
    {
        if (z == 0.f)
            z = 0.f;
        const std::uint32_t bits = std::bit_cast<std::uint32_t>(z);
        return (bits & 0x80000000u) ? ~bits : (bits | 0x80000000u);
    }

    constexpr std::uint64_t make(DrawPass pass, RenderLayer layer, float z, std::uint32_t texture = 0)
    {
        static_assert(static_cast<unsigned>(RenderLayer::UI) < 64, "RenderLayer must fit 6 bits");
        const std::uint32_t tex = texture < kMaxTexture ? texture : kMaxTexture;
        return (static_cast<std::uint64_t>(pass) << 62) |
               (static_cast<std::uint64_t>(layer) << 56) |
               (static_cast<std::uint64_t>(orderedZ(z)) << 24) |
               static_cast<std::uint64_t>(tex);
    }
}

} // namespace engine
