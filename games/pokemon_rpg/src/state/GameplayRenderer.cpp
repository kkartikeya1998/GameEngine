#include "pokemon_rpg/state/GameplayRenderer.h"

#include <algorithm>
#include <cmath>
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/physics/Boxes.h"
#include "engine/render/Culling.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/MapRenderer.h"
#include "pokemon_rpg/state/MoveHitBoxRenderer.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"
#include "pokemon_rpg/state/ShadowRenderer.h"
#include "pokemon_rpg/state/WaveRenderer.h"

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/ecs/graphics/CatchEffect.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/HitFlash.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/TextPlacement.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/interaction/DropBounce.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AssetDatabase;
using engine::CameraView;
using engine::CollisionComponent;
using engine::Color;
using engine::EntityID;
using engine::FontHandle;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderAnchor;
using engine::RenderSystem;
using engine::ResolvedSprite;
using engine::ResourceCache;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::TextOutline;
using engine::Vec2f;
using engine::kUnbounded;
namespace Boxes = engine::Boxes;
namespace Culling = engine::Culling;

GameplayRenderer::GameplayRenderer(ResourceCache &resources, const AssetDatabase &assets, const GameConfig &config)
    : resources_(resources), assets_(assets), config_(config)
{
}

namespace
{
    // Leaves of a sprite that stands on its bottom the rows of its pose's part. False if none are left.
    bool cutToPart(ResolvedSprite &sprite, const EffectPoseComponent &pose)
    {
        if (pose.part == EffectPart::Whole)
            return true;
        const int rows = sprite.textureRect.size.y;
        const float lineY = sprite.pivot.y - pose.cut;
        const int below = std::clamp(static_cast<int>(std::lround((sprite.y - lineY) / sprite.renderScale)), 0, rows);
        if (pose.part == EffectPart::Below)
        {
            sprite.textureRect.position.y += rows - below;
            sprite.textureRect.size.y = below;
        }
        else
        {
            sprite.textureRect.size.y = rows - below;
            sprite.y -= static_cast<float>(below) * sprite.renderScale;
        }
        return sprite.textureRect.size.y > 0;
    }

    // `centre` moved by `by`, but not so that a view `view` long shows more of what is
    // beyond a map `map` long than it does already.
    float shaken(float centre, float by, float view, float map)
    {
        return std::clamp(centre + by, std::min(centre, view / 2.f), std::max(centre, map - view / 2.f));
    }

    // A text's shadow or border: how far it reaches beyond the letters, in px, and its colour.
    constexpr float kTextEdgeWidth = 1.f;
    constexpr Color kTextEdgeColor{20, 20, 30};

    void submitWorldText(RenderSystem &renderSystem, FontHandle font, const TextRenderComponent &text,
                         const PositionComponent &pos)
    {
        const float left = textLeft(
            text, pos.x, text.centred ? renderSystem.textWidth(font, text.text, text.characterSize) : 0.f);
        Color edge = kTextEdgeColor;
        edge.a = text.color.a; // or it would stay when the text has faded
        // Just before the text at the same depth: equal draws keep their order (D36).
        if (text.edge == TextEdge::Shadow)
            renderSystem.submitText(text.layer, pos.y, font, text.text, left + kTextEdgeWidth, pos.y + kTextEdgeWidth,
                                    text.characterSize, edge, false, {}, text.stretchX);
        renderSystem.submitText(text.layer, pos.y, font, text.text, left, pos.y, text.characterSize, text.color, false,
                                text.edge == TextEdge::Border ? TextOutline{kTextEdgeWidth, edge} : TextOutline{},
                                text.stretchX);
    }
}

CameraView GameplayRenderer::render(RenderSystem &renderSystem, const GameSession &session, FontHandle font,
                                    std::optional<PlayerHudRenderer::Notice> levelUp, Vec2f shake) const
{
    const Registry &registry = session.world().registry(); // render only reads

    const Map &map = session.activeMap();

    std::optional<CameraView> camera = session.cameraView();
    if (camera)
    {
        camera->centerX = shaken(camera->centerX, shake.x, camera->viewWidth,
                                 static_cast<float>(map.getWidth()) * config_.tileSize);
        camera->centerY = shaken(camera->centerY, shake.y, camera->viewHeight,
                                 static_cast<float>(map.getHeight()) * config_.tileSize);
        renderSystem.setCameraView(*camera);
    }
    const CameraView view = camera.value_or(CameraView{}); // no camera: every tile is submitted

    // Only the tiles in the camera view, plus one tile around it (D36).
    const Culling::TileRange tiles =
        Culling::visibleTiles(view, config_.tileSize, map.getWidth(), map.getHeight());
    MapRenderer::submitTiles(renderSystem, resources_, map, tiles);

    // Under the sprites: on the ground layer, or just behind their entity on a top (D87).
    ShadowRenderer::submit(renderSystem, registry, assets_, config_.shadow, config_.jump.height * config_.tileSize);

    registry.each<SpriteAssetComponent, SpriteFrameComponent, PositionComponent>(
        [&](EntityID id, const SpriteAssetComponent &asset, const SpriteFrameComponent &frame,
            const PositionComponent &pos)
    {
        if (FaintEffect::isHidden(registry, id))
            return;
        const auto *elevation = registry.get<ElevationComponent>(id);
#ifdef ENGINE_DEBUG
        if (const auto *collision = registry.get<CollisionComponent>(id))
        {
            // The footprint on the ground plane, and the top raised by its height when it has one.
            const AABB box = collision->resolve(pos.x, pos.y);
            renderSystem.submitDebugRect(box.x, box.y, box.width, box.height);
            const float top = Boxes::spanOf(collision, elevation ? elevation->z : 0.f).top;
            if (top != kUnbounded)
                renderSystem.submitDebugRect(box.x, box.y - top, box.width, box.height);
        }
#endif
        // Raised by its z, and in front of what it stands on or is over (docs/10_height, *The model* 6).
        const auto *pose = registry.get<EffectPoseComponent>(id); // a move's effect
        const auto *bounce = registry.get<DropBounceComponent>(id); // an item that was just dropped
        const auto *ball = registry.get<ThrownBallComponent>(id);
        const float z = elevation ? elevation->z : pose ? pose->z : bounce ? bounce->z : ball ? ball->z : 0.f;
        const float depth = elevation ? spriteDepth(asset, pos, elevation->floor) : spriteDepth(asset, pos);
        // The frame's offset (the clip's pivot, image px) moves the drawing, not the depth.
        ResolvedSprite sprite{frame.texturePath, frame.textureRect, frame.sourceTileSize, asset.renderScale,
                              pos.x + frame.offset.x * asset.renderScale,
                              pos.y - z + frame.offset.y * asset.renderScale};
        sprite.flash = HitFlash::whiteOf(registry, id, config_.battle);
        if (const auto *flash = registry.get<SpriteFlashComponent>(id)) // E07: white during an evolution
            sprite.flash = std::max(sprite.flash, flash->white);
        if (const auto caught = CatchEffect::poseOf(registry, id)) // red, into the ball
        {
            sprite.flash = 1.f;
            sprite.flashColor = CatchEffect::kColor;
            sprite.renderScale *= caught->scale;
            sprite.x = pos.x + caught->shift.x + frame.offset.x * sprite.renderScale;
            sprite.y = pos.y - z + caught->shift.y + frame.offset.y * sprite.renderScale;
        }
        if (ball) // turned around the picture's middle
        {
            sprite.rotation = ball->rotation;
            sprite.pivot = {sprite.x,
                            sprite.y - static_cast<float>(frame.textureRect.size.y) * asset.renderScale / 2.f};
        }
        if (pose)
        {
            sprite.rotation = pose->rotation;
            sprite.mirrored = pose->mirrored;
            sprite.pivot = {pos.x, pos.y - z};
            sprite.stretchX = pose->stretchX;
            if (!cutToPart(sprite, *pose))
                return;
        }
        renderSystem.submit(asset.layer, depth, sprite, RenderAnchor::CenterBottom);
    });

    WaveRenderer::submit(renderSystem, registry);
#ifdef ENGINE_DEBUG
    MoveHitBoxRenderer::submit(renderSystem, registry);
#endif

    if (font.valid())
        registry.each<TextRenderComponent, PositionComponent>(
            [&](EntityID, const TextRenderComponent &text, const PositionComponent &pos)
        {
            submitWorldText(renderSystem, font, text, pos);
        });

    // The player HUD (E06): screen space, bottom left; only the bars without a font.
    PlayerHudRenderer::submit(renderSystem, registry, assets_, session.player(), font,
                              config_.playerHud, config_.battle.healthBar, levelUp);

    return view;
}

} // namespace pokemon_rpg
