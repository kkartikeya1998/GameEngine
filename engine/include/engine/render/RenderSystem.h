#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>
#include <unordered_set>

#include "engine/render/IRenderer.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/atlases/TileAtlas.h"
#include "engine/render/ResolvedSprite.h"
#include "engine/render/TileDrawInfo.h"
#include "engine/render/CameraView.h"
#include "engine/render/Color.h"
#include "engine/render/DrawCommands.h"
#include "engine/render/ResolvedText.h"
#include "engine/resources/ResourceHandles.h"

// ---------------------------------------------------------------------------
// RenderSystem.h — owns the frame's draw commands and their sort.
// Does NOT know about the world, the gameplay session or states; callers (GameplayState,
// PauseState, ...) submit fully-formed draw requests during their Render().
// Still owns the tile-atlas lookup, since that's a repository-facing
// resolution step, not a per-state concern.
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
    // An empty tileSpritesheetPath means the game draws no grid tiles: no
    // atlas is built and submitTile skips (logged once). A path that is set
    // but doesn't load throws AssetLoadException (see Atlas).
    RenderSystem(std::unique_ptr<IRenderer> renderer,
                 ResourceCache &resources,
                 const ComponentAssetRepository<RenderAssetMetadata> &renderRepository,
                 const std::filesystem::path &tileSpritesheetPath,
                 int tileSize);

    // Call once per real frame, before any state's Render() runs.
    void beginFrame();
    void SetCameraView(const CameraView &view);

    // Queue a world-space sprite draw. Sorted by (layer, z) at endFrame(). A
    // sprite without a texture handle has its texturePath looked up in the
    // cache. Culled (not queued) if it lies outside the camera view + margin.
    void submit(RenderLayer layer, float z, ResolvedSprite sprite, RenderAnchor anchor);

    // Queue a debug rect outline (world-space). Drawn after the sorted pass,
    // same as today's debug overlay behavior.
    void submitDebugRect(float x, float y, float width, float height);

    // Queue a flat-colored rect, e.g. pause overlay. World-space by default;
    // screenSpace=true skips the camera view transform (fullscreen overlays).
    void submitRect(RenderLayer layer, float z, float x, float y, float width, float height, Color color, bool screenSpace = false);

    // Resolves a tile's texture rect via the atlas and submits it.
    // Kept here (not GameplayState) since it needs tileAtlas_.
    // If the tile's name doesn't resolve in the atlas, or there is no tile
    // sheet, the tile is skipped (not drawn) and logged once — see RenderSystem.cpp.
    void submitTile(int gridX, int gridY, const TileDrawInfo &tile);

    // Stores the text as data; the font is drawn from the cache at endFrame.
    void submitText(RenderLayer layer, float z, FontHandle font, const std::string &text,
                    float x, float y, unsigned int characterSize, Color color, bool screenSpace = false);

    // Size of screen space in pixels (see IRenderer::viewportSize). UI lays
    // out against this, not against compile-time constants.
    Vec2f viewportSize() const;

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
    // Holds the tile sheet's handle; the cache owns the texture. Empty when the
    // game has no tile sheet.
    std::optional<TileAtlas> tileAtlas_;
    int tileSize_; // world pixels per grid cell, for submitTile
    CameraView currentCamera_;

    std::vector<DrawCommand> commands_;
    std::vector<SpriteDraw> sprites_;
    std::vector<RectDraw> rects_; // flat rects and debug rects
    std::vector<ResolvedText> texts_;

    FrameStats stats_;
    FrameStats lastStats_;
    std::chrono::steady_clock::time_point lastStatsLog_{};

    std::unordered_set<std::string> warnedMissingTiles_;
    bool warnedNoTileSheet_ = false;
};