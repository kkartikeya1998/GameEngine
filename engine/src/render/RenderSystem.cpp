#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "engine/utility/Assert.h"
#include "engine/logging/Logger.h"
#include <algorithm>
#include <format>

RenderSystem::RenderSystem(std::unique_ptr<IRenderer> renderer,
                           ResourceCache &resources,
                           const ComponentAssetRepository<RenderAssetMetadata> &renderRepository,
                           const std::filesystem::path &tileSpritesheetPath,
                           int tileSize)
    : renderer_(std::move(renderer)), resources_(resources),
      tileAtlas_(resources, tileSpritesheetPath, renderRepository),
      tileSize_(tileSize)
{
    // A null renderer here means the one call site that constructs
    // RenderSystem (Application) was changed to pass something other than a
    // freshly-made_unique concrete renderer — a wiring/logic bug, not a
    // condition that can arise from bad data or a bad frame at runtime.
    // That's an assertion, not an exception (exceptions/Assert.h): it fails
    // loudly and immediately in every build rather than surfacing later
    // as a null-deref somewhere in endFrame().
    ENGINE_ASSERT_MSG(renderer_ != nullptr, "RenderSystem constructed with a null renderer");
}

void RenderSystem::beginFrame()
{
    queue_.clear();
    debugQueue_.clear();
}

void RenderSystem::SetCameraView(const CameraView &view)
{
    currentCamera_ = view;
}

void RenderSystem::submit(RenderLayer layer, float z, ResolvedSprite sprite, RenderAnchor anchor)
{
    if (!sprite.texture.valid())
        sprite.texture = resources_.texture(sprite.texturePath);
    queue_.push_back(Renderable{layer, z, false, SpriteDraw{std::move(sprite), anchor}});
}

void RenderSystem::submitDebugRect(float x, float y, float width, float height)
{
    debugQueue_.push_back(DebugRectDraw{x, y, width, height});
}

void RenderSystem::submitRect(RenderLayer layer, float z, float x, float y,
                              float width, float height, Color color, bool screenSpace)
{
    queue_.push_back(Renderable{layer, z, screenSpace, RectDraw{x, y, width, height, color}});
}

void RenderSystem::submitTile(int gridX, int gridY, const TileDrawInfo &tile)
{
    
    Result<SpriteRegion, AssetError> result = tileAtlas_.getTileSprite(tile.frameName);
    if (!result)
    {
        if (warnedMissingTiles_.insert(tile.frameName).second)
            LOG_ERROR(std::format("RenderSystem: {} — skipping tile draw", result.error().toString()));
        return;
    }

    const SpriteRegion &region = result.value();

    ResolvedSprite sprite;
    sprite.texture = tileAtlas_.texture();
    sprite.textureRect = region.subrect;
    sprite.sourceTileSize = region.sourceTileSize;
    sprite.renderScale = tile.renderScale;
    sprite.x = static_cast<float>(gridX * tileSize_);
    sprite.y = static_cast<float>(gridY * tileSize_);

    submit(tile.layer, tile.z, sprite, RenderAnchor::TopLeft);
}

void RenderSystem::submitText(RenderLayer layer, float z,
                              FontHandle font, const std::string &text,
                              float x, float y, unsigned int characterSize,
                              Color color, bool screenSpace)
{
    ENGINE_ASSERT_MSG(font.valid(), "RenderSystem::submitText: invalid font handle");
    queue_.push_back(Renderable{layer, z, screenSpace,
                                TextDraw{ResolvedText{font, text, Vec2f{x, y}, characterSize, color}}});
}

void RenderSystem::endFrame()
{
    renderer_->clear();

    std::stable_sort(queue_.begin(), queue_.end(),
                     [](const Renderable &a, const Renderable &b)
                     {
                         return a.layer != b.layer ? a.layer < b.layer : a.z < b.z;
                     });
    auto draw = [this](const Renderable &r)
    {
        std::visit([this, screenSpace = r.screenSpace](const auto &payload)
                   {
            using T = std::decay_t<decltype(payload)>;
            if constexpr (std::is_same_v<T, SpriteDraw>)
                renderer_->drawEntity(payload.sprite, payload.anchor);
            else if constexpr (std::is_same_v<T, RectDraw>)
                renderer_->drawRect(payload.x, payload.y, payload.width, payload.height, payload.color, screenSpace);
            else if constexpr (std::is_same_v<T, TextDraw>)
                renderer_->drawText(payload.text); }, r.payload);
    };

    renderer_->beginWorldView(currentCamera_);
    for (auto &r : queue_)
        if (!r.screenSpace)
            draw(r);
    for (auto &r : debugQueue_)
        renderer_->drawDebugRect(r.x, r.y, r.width, r.height);

    renderer_->setDefaultView();
    for (auto &r : queue_)
        if (r.screenSpace)
            draw(r);

    renderer_->present();
}

Vec2f RenderSystem::viewportSize() const
{
    return renderer_->viewportSize();
}

bool RenderSystem::isOpen() const
{
    return renderer_->isOpen();
}

std::optional<sf::Event> RenderSystem::pollEvent()
{
    return renderer_->pollEvent();
}