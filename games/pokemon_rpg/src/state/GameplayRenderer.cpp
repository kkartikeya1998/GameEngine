#include "pokemon_rpg/state/GameplayRenderer.h"

#include <algorithm>
#include <cmath>
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/input/InputManager.h"
#include "engine/render/Culling.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceCache.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/AimMarkerRenderer.h"
#include "pokemon_rpg/state/BattleAreaRenderer.h"
#include "pokemon_rpg/state/BattleFadeRenderer.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/state/MapRenderer.h"
#include "pokemon_rpg/state/MoveHitBoxRenderer.h"
#include "pokemon_rpg/state/OpponentListRenderer.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"
#include "pokemon_rpg/state/ShadowRenderer.h"
#include "pokemon_rpg/state/WaveRenderer.h"

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"
#include "pokemon_rpg/ecs/graphics/FaintEffect.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "pokemon_rpg/ecs/collision/CollisionQuery.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/CameraComponent.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::AssetDatabase;
using engine::CameraComponent;
using engine::CameraView;
using engine::CollisionComponent;
using engine::EntityID;
using engine::FontHandle;
using engine::InputManager;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderAnchor;
using engine::RenderSystem;
using engine::ResolvedSprite;
using engine::ResourceCache;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::windowToWorld;
namespace Culling = engine::Culling;

GameplayRenderer::GameplayRenderer(ResourceCache &resources, const AssetDatabase &assets, const InputManager &input,
                                   const GameConfig &config)
    : resources_(resources), assets_(assets), input_(input), config_(config)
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
}

CameraView GameplayRenderer::render(RenderSystem &renderSystem, const GameSession &session, FontHandle font,
                                    std::optional<PlayerHudRenderer::Notice> levelUp,
                                    std::optional<SendOutNoticeRenderer::Notice> sentOut) const
{
    const Registry &registry = session.world().registry(); // render only reads

    CameraView view; // no camera: every tile is submitted
    if (const auto *cam = registry.get<CameraComponent>(session.camera()))
    {
        view = CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight};
        renderSystem.setCameraView(view);
    }

    const Map &map = session.activeMap();
    const BattleDirector &battles = session.battles();
    // A battle with a venue begins before its field is there: until then, in
    // the first fade, the scene looks as it did before (D152).
    const bool fieldToCome = battles.phase() == BattlePhase::Intro && !battles.atVenue();

    // Only the tiles in the camera view, plus one tile around it (D36).
    const Culling::TileRange tiles =
        Culling::visibleTiles(view, config_.tileSize, map.getWidth(), map.getHeight());
    MapRenderer::submitTiles(renderSystem, resources_, map, tiles);

    // A running battle's area (D139, D141): on the ground, its outside over the sprites.
    if (const std::optional<BattleArea> area = battles.area())
        BattleAreaRenderer::submit(renderSystem, *area, view, config_.battle.areaLook);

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
            const float top = CollisionQuery::spanOf(collision, elevation ? elevation->z : 0.f).top;
            if (top != kUnbounded)
                renderSystem.submitDebugRect(box.x, box.y - top, box.width, box.height);
        }
#endif
        // Raised by its z, and in front of what it stands on or is over (docs/10_height, *The model* 6).
        const auto *pose = registry.get<EffectPoseComponent>(id); // a move's effect
        const float z = elevation ? elevation->z : (pose ? pose->z : 0.f);
        const float depth = elevation ? spriteDepth(asset, pos, elevation->floor) : spriteDepth(asset, pos);
        // The frame's offset (the clip's pivot, image px) moves the drawing, not the depth.
        ResolvedSprite sprite{frame.texturePath, frame.textureRect, frame.sourceTileSize, asset.renderScale,
                              pos.x + frame.offset.x * asset.renderScale,
                              pos.y - z + frame.offset.y * asset.renderScale};
        if (const auto *flash = registry.get<SpriteFlashComponent>(id)) // E07: white during an evolution
            sprite.flash = flash->white;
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

    // After the sprites, on a layer above them (B07).
    if (!fieldToCome)
        HealthBarRenderer::submit(renderSystem, registry, config_.battle.healthBar);
    // The aim marker, during a battle only. Through this frame's view, so it
    // sits under the mouse even while the camera moves; update's aim lags by
    // that frame (D59).
    const InputManager &input = input_;
    if (!fieldToCome)
        AimMarkerRenderer::submit(renderSystem, registry, session.player(),
                                  windowToWorld(input.mousePosition(), input.windowSize(), view),
                                  config_.battle.aimMarker);

    if (font.valid())
        registry.each<TextRenderComponent, PositionComponent>(
            [&](EntityID, const TextRenderComponent &text, const PositionComponent &pos)
        {
            renderSystem.submitText(text.layer, pos.y, font, text.text, pos.x, pos.y, text.characterSize, text.color, false);
        });

    // The player HUD (E06): screen space, bottom left; only the bars without a font.
    PlayerHudRenderer::submit(renderSystem, registry, assets_, session.player(), font,
                              config_.playerHud, config_.battle.healthBar, levelUp);
    // Bottom right, the running battle's opponents (D134); none without a battle.
    if (!fieldToCome)
        OpponentListRenderer::submit(renderSystem, registry, assets_, battles.opponents(), font, config_);
    // Top centre, the next of a led team (D157).
    if (sentOut)
        SendOutNoticeRenderer::submit(renderSystem, font, *sentOut, config_.playerHud);

    // Last, over the world and the HUD (D152).
    BattleFadeRenderer::submit(renderSystem, battles.phase(), battles.phaseProgress());

    return view;
}

} // namespace pokemon_rpg
