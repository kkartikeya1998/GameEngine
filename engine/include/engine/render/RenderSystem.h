#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/render/IRenderer.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/ResolvedSprite.h"
#include "engine/render/TileDrawInfo.h"
#include "engine/render/CameraView.h"
#include "engine/render/Color.h"
#include "engine/render/DrawCommands.h"
#include "engine/render/ResolvedText.h"
#include "engine/resources/ResourceHandles.h"

namespace engine
{
class ResourceCache;

// ---------------------------------------------------------------------------
// RenderSystem.h — owns the frame's draw commands and their sort.
// Does NOT know about the world, the gameplay session or states; callers (GameplayState,
// PauseState, ...) submit fully-formed draw requests during their render().
//
// Each submission becomes a small POD command {sort key, kind, payload index}
// (D36). endFrame sorts the commands by (SortKey, submission order) and draws
// them: world pass (camera view), debug overlay, screen pass (default view).
// World-space sprites outside the camera view plus a one-tile margin are
// dropped at submit (culled); set the camera before submitting.
// ---------------------------------------------------------------------------
class RenderSystem
{
public:
    // resources must outlive the RenderSystem (Application declares it first).
    // tileSize: world pixels per grid cell, for submitTile and the cull margin.
    RenderSystem(std::unique_ptr<IRenderer> renderer, ResourceCache &resources, int tileSize);

    // Call once per real frame, before any state's render() runs.
    void beginFrame();
    void setCameraView(const CameraView &view);
    // The view set last: what is submitted for the world is drawn with it.
    const CameraView &cameraView() const { return currentCamera_; }

    // Queue a world-space sprite draw. Sorted by (layer, z) at endFrame(). A
    // sprite without a texture handle has its texturePath looked up in the
    // cache. Culled (not queued) if it lies outside the camera view + margin.
    // Its flash is clamped to 0..1. With screenSpace=true its position and pivot
    // are screen pixels, and it is never culled.
    void submit(RenderLayer layer, float z, ResolvedSprite sprite, RenderAnchor anchor, bool screenSpace = false);

    // Queue a debug rect outline (world-space). Drawn after the sorted pass,
    // same as today's debug overlay behavior.
    void submitDebugRect(float x, float y, float width, float height);

    // Queue a flat-colored rect, e.g. pause overlay. World-space by default;
    // screenSpace=true skips the camera view transform (fullscreen overlays).
    void submitRect(RenderLayer layer, float z, float x, float y, float width, float height, Color color, bool screenSpace = false);

    // Queue a flat-colored ring: what lies between two circles around `center`.
    // innerRadius 0 (or less) gives a disc, a thin ring the outline of a circle,
    // and an outer circle beyond the view everything outside the inner one.
    // Nothing is queued if outerRadius isn't more than innerRadius. Not culled.
    void submitRing(RenderLayer layer, float z, Vec2f center, float innerRadius, float outerRadius, Color color,
                    bool screenSpace = false);

    // Queue a sprite whose top left corner is the grid cell's. Asserts on an
    // invalid texture handle.
    void submitTile(int gridX, int gridY, const TileDrawInfo &tile);

    // Stores the text as data; the font is drawn from the cache at endFrame.
    // (x, y) is the top left of the text without its outline. It is drawn stretchX
    // times as wide as textWidth says, at the same height.
    void submitText(RenderLayer layer, float z, FontHandle font, const std::string &text,
                    float x, float y, unsigned int characterSize, Color color, bool screenSpace = false,
                    TextOutline outline = {}, float stretchX = 1.f);

    // Size of screen space in pixels (see IRenderer::viewportSize). UI lays
    // out against this, not against compile-time constants.
    Vec2f viewportSize() const;

    // ResourceCache::textWidth: how wide one line of text is drawn, for UI
    // that wraps or aligns text.
    float textWidth(FontHandle font, const std::string &text, unsigned int characterSize) const;

    // Sorts the queue, draws everything, presents. beginFrame clears the queue.
    void endFrame();

    bool isOpen() const;

    // Draw counts of one frame: every submission, and the world sprites
    // culled. Debug builds also log the last frame's counts every 5 s.
    struct FrameStats
    {
        std::size_t submitted = 0;
        std::size_t culled = 0;
    };
    // The counts of the last frame drawn by endFrame().
    const FrameStats &lastFrameStats() const { return lastStats_; }

private:
    enum class DrawKind : std::uint8_t
    {
        Sprite,
        Rect,
        Ring,
        Text,
        DebugRect
    };
    // POD command: sorting moves these, never the payloads.
    struct DrawCommand
    {
        std::uint64_t key;
        std::uint32_t index; // into the payload vector of its kind
        DrawKind kind;
    };
    struct RectDraw
    {
        FloatRect rect;
        Color color;
    };

    void push(std::uint64_t key, DrawKind kind, std::size_t index);
    void logStats();

    std::unique_ptr<IRenderer> renderer_;
    ResourceCache &resources_; // owned by Application, declared before the RenderSystem
    int tileSize_; // world pixels per grid cell
    CameraView currentCamera_;

    std::vector<DrawCommand> commands_;
    std::vector<SpriteDraw> sprites_;
    std::vector<RectDraw> rects_; // flat rects and debug rects
    std::vector<RingDraw> rings_;
    std::vector<ResolvedText> texts_;

    FrameStats stats_;
    FrameStats lastStats_;
    std::chrono::steady_clock::time_point lastStatsLog_{};
};

} // namespace engine
