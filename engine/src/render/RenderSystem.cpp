#include "engine/render/RenderSystem.h"
#include "engine/render/Culling.h"
#include "engine/render/SortKey.h"
#include "engine/resources/ResourceCache.h"
#include "engine/utility/Assert.h"
#include "engine/logging/Logger.h"
#include <algorithm>
#include <format>

namespace engine
{
RenderSystem::RenderSystem(std::unique_ptr<IRenderer> renderer, ResourceCache &resources, int tileSize)
    : renderer_(std::move(renderer)), resources_(resources), tileSize_(tileSize)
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
    commands_.clear();
    sprites_.clear();
    rects_.clear();
    rings_.clear();
    texts_.clear();
    stats_ = FrameStats{};
}

void RenderSystem::setCameraView(const CameraView &view)
{
    currentCamera_ = view;
}

void RenderSystem::push(std::uint64_t key, DrawKind kind, std::size_t index)
{
    commands_.push_back(DrawCommand{key, static_cast<std::uint32_t>(index), kind});
}

void RenderSystem::submit(RenderLayer layer, float z, ResolvedSprite sprite, RenderAnchor anchor, bool screenSpace)
{
    ++stats_.submitted;
    if (!sprite.texture.valid())
        sprite.texture = resources_.texture(sprite.texturePath);

    const SpriteDraw draw{sprite.texture, sprite.textureRect, Vec2f{sprite.x, sprite.y}, sprite.renderScale, anchor,
                          std::clamp(sprite.flash, 0.f, 1.f), sprite.rotation, sprite.mirrored, sprite.pivot,
                          sprite.stretchX, sprite.flashColor};
    if (!screenSpace && Culling::hasView(currentCamera_))
    {
        const float margin = static_cast<float>(tileSize_);
        const FloatRect view = Culling::viewRect(currentCamera_);
        const FloatRect visible{view.position - Vec2f{margin, margin}, view.size + Vec2f{2.f * margin, 2.f * margin}};
        if (!visible.intersects(draw.bounds()))
        {
            ++stats_.culled;
            return;
        }
    }

    sprites_.push_back(draw);
    push(SortKey::make(screenSpace ? DrawPass::Screen : DrawPass::World, layer, z, draw.texture.id), DrawKind::Sprite,
         sprites_.size() - 1);
}

void RenderSystem::submitDebugRect(float x, float y, float width, float height)
{
    ++stats_.submitted;
    rects_.push_back(RectDraw{FloatRect{Vec2f{x, y}, Vec2f{width, height}}, Color::Red});
    push(SortKey::make(DrawPass::Debug, RenderLayer::Background, 0.f), DrawKind::DebugRect, rects_.size() - 1);
}

void RenderSystem::submitRect(RenderLayer layer, float z, float x, float y,
                              float width, float height, Color color, bool screenSpace)
{
    ++stats_.submitted;
    rects_.push_back(RectDraw{FloatRect{Vec2f{x, y}, Vec2f{width, height}}, color});
    push(SortKey::make(screenSpace ? DrawPass::Screen : DrawPass::World, layer, z), DrawKind::Rect, rects_.size() - 1);
}

void RenderSystem::submitRing(RenderLayer layer, float z, Vec2f center, float innerRadius, float outerRadius,
                              Color color, bool screenSpace)
{
    const float inner = std::max(0.f, innerRadius);
    if (!(outerRadius > inner))
        return;
    ++stats_.submitted;
    rings_.push_back(RingDraw{center, inner, outerRadius, color});
    push(SortKey::make(screenSpace ? DrawPass::Screen : DrawPass::World, layer, z), DrawKind::Ring, rings_.size() - 1);
}

void RenderSystem::submitTile(int gridX, int gridY, const TileDrawInfo &tile)
{
    ENGINE_ASSERT_MSG(tile.texture.valid(), "RenderSystem::submitTile: invalid texture handle");

    ResolvedSprite sprite;
    sprite.texture = tile.texture;
    sprite.textureRect = tile.textureRect;
    sprite.sourceTileSize = tile.textureRect.size.x;
    sprite.renderScale = tile.renderScale;
    sprite.x = static_cast<float>(gridX * tileSize_);
    sprite.y = static_cast<float>(gridY * tileSize_);

    submit(tile.layer, tile.z, sprite, RenderAnchor::TopLeft);
}

void RenderSystem::submitText(RenderLayer layer, float z,
                              FontHandle font, const std::string &text,
                              float x, float y, unsigned int characterSize,
                              Color color, bool screenSpace, TextOutline outline, float stretchX)
{
    ENGINE_ASSERT_MSG(font.valid(), "RenderSystem::submitText: invalid font handle");
    ++stats_.submitted;
    texts_.push_back(ResolvedText{font, text, Vec2f{x, y}, characterSize, color, outline, stretchX});
    push(SortKey::make(screenSpace ? DrawPass::Screen : DrawPass::World, layer, z, font.id),
         DrawKind::Text, texts_.size() - 1);
}

void RenderSystem::endFrame()
{
    renderer_->clear();

    // Equal keys keep submission order (D36).
    std::stable_sort(commands_.begin(), commands_.end(),
                     [](const DrawCommand &a, const DrawCommand &b) { return a.key < b.key; });

    renderer_->beginWorldView(currentCamera_);
    bool screenView = false;
    for (const DrawCommand &command : commands_)
    {
        const bool screen = (command.key >> 62) == static_cast<std::uint64_t>(DrawPass::Screen);
        if (screen && !screenView)
        {
            renderer_->setDefaultView();
            screenView = true;
        }

        switch (command.kind)
        {
        case DrawKind::Sprite:
            renderer_->drawSprite(sprites_[command.index]);
            break;
        case DrawKind::Rect:
        {
            const RectDraw &r = rects_[command.index];
            renderer_->drawRect(r.rect.position.x, r.rect.position.y, r.rect.size.x, r.rect.size.y, r.color, screen);
            break;
        }
        case DrawKind::Ring:
            renderer_->drawRing(rings_[command.index]);
            break;
        case DrawKind::Text:
            renderer_->drawText(texts_[command.index]);
            break;
        case DrawKind::DebugRect:
        {
            const FloatRect &r = rects_[command.index].rect;
            renderer_->drawDebugRect(r.position.x, r.position.y, r.size.x, r.size.y);
            break;
        }
        }
    }
    if (!screenView)
        renderer_->setDefaultView();

    renderer_->present();

    lastStats_ = stats_;
    logStats();
}

void RenderSystem::logStats()
{
#ifdef ENGINE_DEBUG
    const auto now = std::chrono::steady_clock::now();
    if (now - lastStatsLog_ < std::chrono::seconds(5))
        return;
    lastStatsLog_ = now;
    LOG_DEBUG(std::format("RenderSystem: {} draws submitted, {} culled (last frame)",
                          lastStats_.submitted, lastStats_.culled));
#endif
}

Vec2f RenderSystem::viewportSize() const
{
    return renderer_->viewportSize();
}

float RenderSystem::textWidth(FontHandle font, const std::string &text, unsigned int characterSize) const
{
    return resources_.textWidth(font, text, characterSize);
}

bool RenderSystem::isOpen() const
{
    return renderer_->isOpen();
}

} // namespace engine
