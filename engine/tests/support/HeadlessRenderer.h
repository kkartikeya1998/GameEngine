#pragma once

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/EngineConfig.h"
#include "engine/input/WindowEvent.h"
#include "engine/render/IRenderer.h"

namespace engine
{
/// @file HeadlessRenderer.h
/// A backend without a window, for tests that run Application (R15).
/// Included as "HeadlessRenderer.h" (engine_test_support).

/// What a HeadlessRenderer is told and what it saw. Owned by the test, and must
/// outlive the Application the renderer is given to.
struct HeadlessRun
{
    /// isOpen() turns false after this many frames (presents), which ends Application::run.
    int frames = 1;
    /// Window events by frame (0 is the first): pollEvent returns them in that frame, in order.
    std::map<int, std::vector<WindowEvent>> events;

    /// Counted by the renderer.
    int presented = 0;
    std::vector<int> sprites;     // per frame: drawSprite calls
    std::vector<int> rects;       // per frame: world drawRect calls
    std::vector<int> screenRects; // per frame: screen-space drawRect calls
    std::vector<int> rings;       // per frame: drawRing calls
    std::vector<int> texts;       // per frame: drawText calls
    Vec2f viewport{0.f, 0.f};     // the window size of the config it was made with
};

/// An IRenderer that draws nothing: it counts the draws of each frame into a
/// HeadlessRun, reports its scripted window events, and closes after
/// HeadlessRun::frames frames. Its viewport is the config's window size.
class HeadlessRenderer : public IRenderer
{
public:
    explicit HeadlessRenderer(HeadlessRun &run) : run_(run) {}

    void clear() override
    {
        run_.sprites.push_back(0);
        run_.rects.push_back(0);
        run_.screenRects.push_back(0);
        run_.rings.push_back(0);
        run_.texts.push_back(0);
    }
    void beginWorldView(const CameraView &) override {}
    void setDefaultView() override {}
    void drawSprite(const SpriteDraw &) override { ++run_.sprites.back(); }
    void drawDebugRect(float, float, float, float) override {}
    void drawRect(float, float, float, float, Color, bool screenSpace) override
    {
        ++(screenSpace ? run_.screenRects : run_.rects).back();
    }
    void drawRing(const RingDraw &) override { ++run_.rings.back(); }
    void drawText(const ResolvedText &) override { ++run_.texts.back(); }
    Vec2f viewportSize() const override { return run_.viewport; }
    void present() override
    {
        ++run_.presented;
        polled_ = 0;
    }
    bool isOpen() const override { return run_.presented < run_.frames; }
    std::optional<WindowEvent> pollEvent() override
    {
        const auto frame = run_.events.find(run_.presented);
        if (frame == run_.events.end() || polled_ >= frame->second.size())
            return std::nullopt;
        return frame->second[polled_++];
    }

private:
    HeadlessRun &run_;        // the test's, declared before the Application
    std::size_t polled_ = 0;  // events of this frame already returned
};

/// A RendererFactory for Application that makes a HeadlessRenderer over `run`.
inline RendererFactory headless(HeadlessRun &run)
{
    return [&run](const EngineConfig &config, ResourceCache &) -> std::unique_ptr<IRenderer>
    {
        run.viewport = Vec2f{static_cast<float>(config.windowWidth), static_cast<float>(config.windowHeight)};
        return std::make_unique<HeadlessRenderer>(run);
    };
}

} // namespace engine
