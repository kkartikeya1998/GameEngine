// SortKey: the 64-bit draw order (S26, D36).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <vector>

#include "engine/render/SortKey.h"

namespace engine
{
namespace
{
    struct Command
    {
        RenderLayer layer;
        float z;
        std::uint32_t texture;
    };

    std::vector<std::size_t> identity(std::size_t n)
    {
        std::vector<std::size_t> order(n);
        std::iota(order.begin(), order.end(), std::size_t{0});
        return order;
    }
}

TEST_CASE("SortKey: ordering matches the old (layer, z, submission) ordering for a fixed set of commands")
{
    // Equal (layer, z) pairs share a texture (as tiles share the sheet), so
    // the texture field never reorders them.
    const std::vector<Command> commands{
        {RenderLayer::Characters, 300.f, 3},
        {RenderLayer::Terrain, 0.f, 1},
        {RenderLayer::Characters, -12.5f, 4},
        {RenderLayer::Terrain, 0.f, 1},
        {RenderLayer::GroundDecoration, 128.f, 2},
        {RenderLayer::Characters, 300.f, 3},
        {RenderLayer::ForegroundEffects, 0.25f, 5},
        {RenderLayer::Background, 1000.f, 6},
        {RenderLayer::Characters, 299.75f, 7},
        {RenderLayer::Terrain, -0.f, 1},
        {RenderLayer::Characters, 1e6f, 8},
    };

    std::vector<std::size_t> old = identity(commands.size());
    std::stable_sort(old.begin(), old.end(), [&](std::size_t a, std::size_t b)
                     {
                         const Command &l = commands[a];
                         const Command &r = commands[b];
                         return l.layer != r.layer ? l.layer < r.layer : l.z < r.z;
                     });

    std::vector<std::size_t> keyed = identity(commands.size());
    std::stable_sort(keyed.begin(), keyed.end(), [&](std::size_t a, std::size_t b)
                     {
                         const Command &l = commands[a];
                         const Command &r = commands[b];
                         return SortKey::make(DrawPass::World, l.layer, l.z, l.texture) <
                                SortKey::make(DrawPass::World, r.layer, r.z, r.texture);
                     });

    CHECK(keyed == old);
}

TEST_CASE("SortKey: z maps to unsigned order monotonically")
{
    const std::vector<float> zs{-1e9f, -300.f, -1.f, -0.5f, -1e-30f, 0.f, 1e-30f, 0.5f, 1.f, 128.f, 1e9f};
    for (std::size_t i = 1; i < zs.size(); ++i)
    {
        INFO("z " << zs[i - 1] << " < " << zs[i]);
        CHECK(SortKey::orderedZ(zs[i - 1]) < SortKey::orderedZ(zs[i]));
    }
    CHECK(SortKey::orderedZ(-0.f) == SortKey::orderedZ(0.f));
}

TEST_CASE("SortKey: pass, then layer, then z, then texture")
{
    using SortKey::make;
    CHECK(make(DrawPass::World, RenderLayer::UI, 1e9f, 99) < make(DrawPass::Debug, RenderLayer::Background, -1e9f, 0));
    CHECK(make(DrawPass::Debug, RenderLayer::UI, 1e9f, 99) < make(DrawPass::Screen, RenderLayer::Background, -1e9f, 0));
    CHECK(make(DrawPass::World, RenderLayer::Terrain, 1e9f, 99) < make(DrawPass::World, RenderLayer::Characters, -1e9f, 0));
    CHECK(make(DrawPass::World, RenderLayer::Characters, 1.f, 99) < make(DrawPass::World, RenderLayer::Characters, 2.f, 0));
    CHECK(make(DrawPass::World, RenderLayer::Characters, 1.f, 1) < make(DrawPass::World, RenderLayer::Characters, 1.f, 2));
    // Untextured draws (rects) come before textured ones at the same (layer, z).
    CHECK(make(DrawPass::Screen, RenderLayer::UI, 0.f) < make(DrawPass::Screen, RenderLayer::UI, 0.f, 1));
    // A texture id past 24 bits saturates instead of spilling into z.
    CHECK(make(DrawPass::World, RenderLayer::Characters, 1.f, 0xFFFFFFFFu) <
          make(DrawPass::World, RenderLayer::Characters, 2.f, 0));
}

} // namespace engine
