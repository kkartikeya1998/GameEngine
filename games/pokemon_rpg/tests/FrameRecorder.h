#pragma once
// What a RenderSystem asked its backend to draw, for tests of a whole frame:
//     Frame frame;
//     RenderSystem renderSystem{std::make_unique<FrameRecorder>(frame), resources, tileSize};
// `frame` outlives the RenderSystem; the caller empties it before each frame.
// Give the aim marker kAimColor (GameConfig::battle.aimMarker.color), so that
// it is told from the other rects of the world.
#include <optional>
#include <string>
#include <vector>

#include "engine/render/IRenderer.h"

namespace pokemon_rpg
{
inline constexpr engine::Color kAimColor{1, 2, 3, 255}; // no other part of the frame has it

// What the backend was asked to draw, one name per run of equal draws.
struct Frame
{
    std::vector<std::string> calls;
    engine::CameraView worldView;
    std::vector<float> spriteFlash;             // of the CenterBottom sprites (entities), in order
    std::vector<engine::Vec2f> spritePositions; // of the same sprites, in order
    std::vector<engine::SpriteDraw> sprites;    // the same sprites, whole
    std::vector<engine::SpriteDraw> hudSprites; // the screen's sprites, in order
    std::vector<engine::FloatRect> bars;        // the world rects that aren't the aim marker, in order
    std::optional<engine::FloatRect> aim;       // the aim marker
    std::vector<engine::FloatRect> debugRects;  // in order
    std::vector<engine::RingDraw> rings;        // in order
    std::vector<engine::ResolvedText> texts;    // the world's texts, whole, in order
    int hudRects = 0;                           // the screen rects
    std::optional<engine::Color> cover;         // the last screen rect that covers the whole screen
    std::vector<std::string> hudTexts;          // the screen texts, in order

    void add(const std::string &call)
    {
        if (calls.empty() || calls.back() != call)
            calls.push_back(call);
    }
};

// Names each draw: "tile" (a top-left sprite), "sprite" (a bottom-centred
// one), "ring", "bar", "aim", "text", "debug", "screen" (the switch to screen
// space), "hud" (a screen rect), "hud sprite" and "hud text".
class FrameRecorder : public engine::IRenderer
{
public:
    explicit FrameRecorder(Frame &frame) : frame_(frame) {}

    void clear() override {}
    void beginWorldView(const engine::CameraView &view) override
    {
        frame_.worldView = view;
        screen_ = false; // a new frame starts in the world
    }
    void setDefaultView() override
    {
        screen_ = true;
        frame_.add("screen");
    }
    void drawSprite(const engine::SpriteDraw &sprite) override
    {
        if (screen_)
        {
            frame_.add("hud sprite");
            frame_.hudSprites.push_back(sprite);
        }
        else if (sprite.anchor == engine::RenderAnchor::TopLeft)
            frame_.add("tile");
        else
        {
            frame_.add("sprite");
            frame_.spriteFlash.push_back(sprite.flash);
            frame_.spritePositions.push_back(sprite.position);
            frame_.sprites.push_back(sprite);
        }
    }
    void drawDebugRect(float x, float y, float width, float height) override
    {
        frame_.add("debug");
        frame_.debugRects.push_back(engine::FloatRect{{x, y}, {width, height}});
    }
    void drawRect(float x, float y, float width, float height, engine::Color color, bool screenSpace) override
    {
        frame_.add(screenSpace ? "hud" : color == kAimColor ? "aim" : "bar");
        if (screenSpace)
        {
            ++frame_.hudRects;
            if (x == 0.f && y == 0.f && width == viewportSize().x && height == viewportSize().y)
                frame_.cover = color;
        }
        else if (color == kAimColor)
            frame_.aim = engine::FloatRect{{x, y}, {width, height}};
        else
            frame_.bars.push_back(engine::FloatRect{{x, y}, {width, height}});
    }
    void drawRing(const engine::RingDraw &ring) override
    {
        frame_.add("ring");
        frame_.rings.push_back(ring);
    }
    void drawText(const engine::ResolvedText &text) override
    {
        frame_.add(screen_ ? "hud text" : "text");
        if (screen_)
            frame_.hudTexts.push_back(text.text);
        else
            frame_.texts.push_back(text);
    }
    engine::Vec2f viewportSize() const override { return {1024.f, 576.f}; }
    void present() override {}
    bool isOpen() const override { return true; }
    std::optional<engine::WindowEvent> pollEvent() override { return std::nullopt; }

private:
    Frame &frame_; // the test's, declared before the RenderSystem
    bool screen_ = false;
};

} // namespace pokemon_rpg
