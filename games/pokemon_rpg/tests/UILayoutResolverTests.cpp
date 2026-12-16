// Tests for UILayoutResolver (pokemon_rpg/ui/UILayoutResolver.h). Since S05 it
// resolves against bounds the caller passes (the viewport,
// RenderSystem::viewportSize), with no compile-time default.
#include <doctest/doctest.h>

#include "pokemon_rpg/ui/UILayoutResolver.h"

namespace pokemon_rpg
{
namespace
{
    const UIRect kViewport = UILayoutResolver::viewportBounds({1024.f, 576.f}); // D2

    UILayout fixed(HorizontalAnchor h, VerticalAnchor v, float w, float hgt, float dx = 0.f, float dy = 0.f)
    {
        return UILayout{h, v, {.mode = UISizeMode::Fixed, .value = {w, hgt}}, {.x = dx, .y = dy}};
    }
}

TEST_SUITE("UILayoutResolver")
{
    TEST_CASE("viewportBounds starts at the origin and spans the viewport")
    {
        CHECK(kViewport.x == 0.f);
        CHECK(kViewport.y == 0.f);
        CHECK(kViewport.width == 1024.f);
        CHECK(kViewport.height == 576.f);
    }

    TEST_CASE("centre anchors centre a fixed-size rect in the bounds")
    {
        // The inventory panel's layout.
        const UIRect r = UILayoutResolver::Resolve(
            fixed(HorizontalAnchor::Center, VerticalAnchor::Center, 400.f, 300.f), kViewport);
        CHECK(r.x == doctest::Approx(312.f));
        CHECK(r.y == doctest::Approx(138.f));
        CHECK(r.width == 400.f);
        CHECK(r.height == 300.f);
    }

    TEST_CASE("bottom anchor plus a negative offset leaves a margin above the bottom edge")
    {
        // The dialogue box's layout: 20 px above the bottom.
        const UIRect r = UILayoutResolver::Resolve(
            fixed(HorizontalAnchor::Center, VerticalAnchor::Bottom, 600.f, 150.f, 0.f, -20.f), kViewport);
        CHECK(r.x == doctest::Approx(212.f));
        CHECK(r.y == doctest::Approx(576.f - 150.f - 20.f));
    }

    TEST_CASE("left/top and right/bottom anchors hug the edges")
    {
        const UIRect topLeft = UILayoutResolver::Resolve(
            fixed(HorizontalAnchor::Left, VerticalAnchor::Top, 10.f, 20.f), kViewport);
        CHECK(topLeft.x == 0.f);
        CHECK(topLeft.y == 0.f);

        const UIRect bottomRight = UILayoutResolver::Resolve(
            fixed(HorizontalAnchor::Right, VerticalAnchor::Bottom, 10.f, 20.f), kViewport);
        CHECK(bottomRight.x == doctest::Approx(1014.f));
        CHECK(bottomRight.y == doctest::Approx(556.f));
    }

    TEST_CASE("percent sizes are fractions of the bounds")
    {
        UILayout layout{HorizontalAnchor::Left, VerticalAnchor::Top, {.mode = UISizeMode::Percent, .value = {0.5f, 0.25f}}, {}};
        const UIRect r = UILayoutResolver::Resolve(layout, kViewport);
        CHECK(r.width == doctest::Approx(512.f));
        CHECK(r.height == doctest::Approx(144.f));
    }

    TEST_CASE("bounds with an origin offset the result")
    {
        const UIRect r = UILayoutResolver::Resolve(
            fixed(HorizontalAnchor::Left, VerticalAnchor::Top, 10.f, 10.f), UIRect{100.f, 50.f, 200.f, 100.f});
        CHECK(r.x == 100.f);
        CHECK(r.y == 50.f);
    }
}

} // namespace pokemon_rpg
