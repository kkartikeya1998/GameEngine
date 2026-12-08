#pragma once

#include <memory>
#include <optional>
#include <functional>
#include <vector>
#include <unordered_set>
#include <SFML/Window/Event.hpp> // pollEvent: leaves the render API in S25

#include "engine/render/IRenderer.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/atlases/TileAtlas.h"
#include "engine/render/ResolvedSprite.h"
#include "engine/render/TileDrawInfo.h"
#include "engine/render/CameraView.h"
#include "engine/render/Color.h"
#include "engine/render/ResolvedText.h"
#include "engine/resources/ResourceHandles.h"

// ---------------------------------------------------------------------------
// RenderSystem.h — owns the frame's renderable queue and the layer/z sort.
// Does NOT know about the world, the gameplay session or states; callers (GameplayState,
// PauseState, ...) submit fully-formed draw requests during their Render().
// Still owns the tile-atlas lookup, since that's a repository-facing
// resolution step, not a per-state concern.
// ---------------------------------------------------------------------------
class RenderSystem
{
public:
    // resources must outlive the RenderSystem (Application declares it first).
    RenderSystem(std::unique_ptr<IRenderer> renderer,
                 ResourceCache &resources,
                 const ComponentAssetRepository<RenderAssetMetadata> &renderRepository,
                 const std::filesystem::path &tileSpritesheetPath,
                 int tileSize);

    // Call once per real frame, before any state's Render() runs.
    void beginFrame();
    void SetCameraView(const CameraView &view);

    // Queue a sprite draw. Sorted by (layer, z) at endFrame(). A sprite
    // without a texture handle has its texturePath looked up in the cache.
    void submit(RenderLayer layer, float z, ResolvedSprite sprite, RenderAnchor anchor);

    // Queue a debug rect outline (world-space). Drawn after the sorted pass,
    // same as today's debug overlay behavior.
    void submitDebugRect(float x, float y, float width, float height);

    // Queue a flat-colored rect, e.g. pause overlay. World-space by default;
    // screenSpace=true skips the camera view transform (fullscreen overlays).
    void submitRect(RenderLayer layer, float z, float x, float y, float width, float height, Color color, bool screenSpace = false);

    // Resolves a tile's texture rect via the atlas and submits it.
    // Kept here (not GameplayState) since it needs tileAtlas_.
    // If the tile's name doesn't resolve in the atlas, the tile is skipped
    // (not drawn) and logged once — see RenderSystem.cpp.
    void submitTile(int gridX, int gridY, const TileDrawInfo &tile);

    // Stores the text as data; the font is drawn from the cache at endFrame.
    void submitText(RenderLayer layer, float z, FontHandle font, const std::string &text,
                    float x, float y, unsigned int characterSize, Color color, bool screenSpace = false);

    // Size of screen space in pixels (see IRenderer::viewportSize). UI lays
    // out against this, not against compile-time constants.
    Vec2f viewportSize() const;

    // Sorts the queue, draws everything, clears the queue, presents.
    void endFrame();

    std::optional<sf::Event> pollEvent();
    bool isOpen() const;

private:
    struct SpriteDraw
    {
        ResolvedSprite sprite;
        RenderAnchor anchor;
    };
    struct RectDraw
    {
        float x, y, width, height;
        Color color;
    };
    struct TextDraw
    {
        ResolvedText text;
    };

    struct Renderable
    {
        RenderLayer layer;
        float z;
        bool screenSpace;
        std::variant<SpriteDraw, RectDraw, TextDraw> payload;
    };

    struct DebugRectDraw
    {
        float x, y, width, height;
    };

    std::unique_ptr<IRenderer> renderer_;
    ResourceCache &resources_; // owned by Application, declared before the RenderSystem
    TileAtlas tileAtlas_; // holds the tile sheet's handle; the cache owns the texture
    int tileSize_; // world pixels per grid cell, for submitTile
    CameraView currentCamera_;

    std::vector<Renderable> queue_;
    std::vector<DebugRectDraw> debugQueue_;
    std::unordered_set<std::string> warnedMissingTiles_;
};