// windowToWorld: window pixels → world point under the camera (B01, D55).

#include <doctest/doctest.h>

#include "engine/render/CameraView.h"

namespace engine
{
namespace
{
    // A 1024×576 view centred on (1000, 500).
    constexpr CameraView kView{1000.f, 500.f, 1024.f, 576.f};

    void checkNear(Vec2f actual, Vec2f expected)
    {
        CHECK(actual.x == doctest::Approx(expected.x));
        CHECK(actual.y == doctest::Approx(expected.y));
    }
}

TEST_CASE("windowToWorld: the window's centre is the view's centre")
{
    checkNear(windowToWorld({640.f, 360.f}, {1280u, 720u}, kView), {1000.f, 500.f});
}

TEST_CASE("windowToWorld: the window's corners are the view's corners")
{
    const Vec2u window{1280u, 720u};
    checkNear(windowToWorld({0.f, 0.f}, window, kView), {488.f, 212.f});
    checkNear(windowToWorld({1280.f, 720.f}, window, kView), {1512.f, 788.f});
    checkNear(windowToWorld({1280.f, 0.f}, window, kView), {1512.f, 212.f});
}

TEST_CASE("windowToWorld: a resized window stretches the view, without a letterbox")
{
    // Twice as wide, same height: a pixel a quarter across is still a quarter across the view.
    checkNear(windowToWorld({640.f, 360.f}, {2560u, 720u}, kView), {744.f, 500.f});
    // Window the same size as the view: one pixel is one world pixel.
    checkNear(windowToWorld({10.f, 20.f}, {1024u, 576u}, kView), {498.f, 232.f});
}

TEST_CASE("windowToWorld: a window with a zero side maps to the view's centre")
{
    checkNear(windowToWorld({100.f, 100.f}, {0u, 720u}, kView), {1000.f, 500.f});
    checkNear(windowToWorld({100.f, 100.f}, {1280u, 0u}, kView), {1000.f, 500.f});
}

} // namespace engine
