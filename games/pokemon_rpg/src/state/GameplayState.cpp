#include <format>
#include <iterator>
#include <string>
#include <utility>

#include "engine/input/InputManager.h"

#include "engine/render/Culling.h"
#include "engine/render/RenderSystem.h"

#include "pokemon_rpg/state/GameplayState.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/events/ProgressionEvents.h"
#include "pokemon_rpg/state/AimMarkerRenderer.h"
#include "pokemon_rpg/state/DamagePopup.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/state/MapRenderer.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"
#include "pokemon_rpg/state/StateFactory.h"

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "pokemon_rpg/ecs/graphics/SpriteDepth.h"
#include "pokemon_rpg/ecs/graphics/SpriteFlashComponent.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::CameraComponent;
using engine::CameraView;
using engine::CollisionComponent;
using engine::Color;
using engine::EntityID;
using engine::FrameTime;
using engine::InputManager;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderAnchor;
using engine::RenderSystem;
using engine::ResolvedSprite;
using engine::SpriteAssetComponent;
using engine::SpriteFrameComponent;
using engine::windowToWorld;
namespace Culling = engine::Culling;

namespace
{
#ifdef ENGINE_DEBUG
    // The F5 binding cycles these scenes to exercise GameSession::requestMapChange.
    constexpr const char *kDebugSceneCycle[] = {"route_1", "viridian_forest"};

    std::string nextDebugScene(const std::string &current)
    {
        const std::size_t count = std::size(kDebugSceneCycle);
        for (std::size_t i = 0; i < count; ++i)
            if (kDebugSceneCycle[i] == current)
                return kDebugSceneCycle[(i + 1) % count];
        return kDebugSceneCycle[0];
    }
#endif
}

GameplayState::GameplayState(GameContext ctx)
    : GameplayState(ctx, ctx.content.uiFont)
{
}

GameplayState::~GameplayState() = default;

GameplayState::GameplayState(GameContext ctx,
                             std::filesystem::path fontPath)
    : ctx_(ctx),
      fontPath_(std::move(fontPath)),
      bindings_(GameplayBindings::makeDefault()),
      presenter_(ctx)
{
    LOG_INFO("Creating state");
}

void GameplayState::onEnter()
{
    LOG_INFO("Entering State");
    // The session starts on entering gameplay, not at app boot. Its constructor
    // enters the scene and spawns the player and camera.
    session_ = std::make_unique<GameSession>(
        SessionDeps{ctx_.engine.assets, ctx_.events, ctx_.config, ctx_.random, presenter_, presenter_,
                    ctx_.sessionContent},
        ctx_.content.startScene);

    // Damage numbers: a fact from the session's battle, shown by presentation.
    subs_.push_back(ctx_.events.subscribe<CombatantDamaged>([this](const CombatantDamaged &hit)
    {
        if (!session_)
            return;
        DamagePopup::Text popup = DamagePopup::of(hit.amount, hit.effectiveness);
        session_->popUp(hit.target, hit.position, std::move(popup.text), popup.color);
    }));

    // Exp and level ups (E05): the level line sits above the exp line.
    subs_.push_back(ctx_.events.subscribe<ExperienceGained>([this](const ExperienceGained &gained)
    {
        if (session_)
            session_->popUp(gained.entity, gained.position, std::format("+{} Exp", gained.amount),
                            Color{120, 200, 255, 255});
    }));
    subs_.push_back(ctx_.events.subscribe<LeveledUp>([this](const LeveledUp &up)
    {
        if (session_)
            session_->popUp(up.entity, {up.position.x, up.position.y - ctx_.config.tileSize * 0.25f},
                            std::format("Lv. {}!", up.level), Color{255, 215, 64, 255});
    }));

    // The cache owns the font (loaded once per process); popups submit its handle.
    if (!fontPath_.empty())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
}

void GameplayState::onExit()
{
    LOG_INFO("Exiting state");
    subs_.clear();
    session_.reset();
}

void GameplayState::update(const FrameTime &frameTime)
{
    LOG_TRACE("Updating State");
    if (!session_)
        return;

    GameplayIntent intent = bindings_.poll(ctx_.engine.input);
    // The mouse in the world, through the last frame's camera view (B10).
    const InputManager &input = ctx_.engine.input;
    intent.control.aim = windowToWorld(input.mousePosition(), input.windowSize(), lastView_);
    if (intent.openPause)
    {
        ctx_.engine.states.push(StateFactory::makePause(ctx_));
        return;
    }
    if (intent.openInventory)
    {
        ctx_.engine.states.push(StateFactory::makeInventory(ctx_, session_->inventory(), session_->player()));
        return;
    }

#ifdef ENGINE_DEBUG
    if (intent.cycleDebugMap)
        session_->requestMapChange(nextDebugScene(session_->sceneId())); // applied at the end of this tick
    if (intent.debugLevelUp)
    {
        ProgressionService &progression = session_->progression();
        (void)progression.grant(session_->player(), progression.toNextLevel(session_->player())); // 0 at level 100
    }
#endif

    session_->tick(frameTime, intent.control);
}

void GameplayState::render(RenderSystem &renderSystem, const FrameTime &)
{
    if (!session_)
        return;

    const Registry &registry = std::as_const(*session_).world().registry(); // render only reads

    CameraView view; // no camera: every tile is submitted
    if (const auto *cam = registry.get<CameraComponent>(session_->camera()))
    {
        view = CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight};
        renderSystem.setCameraView(view);
    }
    lastView_ = view; // for the next Update's aim

    const Map &map = session_->activeMap();

    // Only the tiles in the camera view, plus one tile around it (D36).
    const Culling::TileRange tiles =
        Culling::visibleTiles(view, ctx_.config.tileSize, map.getWidth(), map.getHeight());
    MapRenderer::submitTiles(renderSystem, ctx_.engine.resources, map, tiles);

    registry.each<SpriteAssetComponent, SpriteFrameComponent, PositionComponent>(
        [&]([[maybe_unused]] EntityID id, const SpriteAssetComponent &assetRef, const SpriteFrameComponent &frameRef,
            const PositionComponent &posRef)
    {
        const auto *asset = &assetRef;
        const auto *frame = &frameRef;
        const auto *pos = &posRef;

#ifdef ENGINE_DEBUG
        if (const auto *collision = registry.get<CollisionComponent>(id))
        {
            const AABB box = collision->resolve(pos->x, pos->y);
            renderSystem.submitDebugRect(box.x, box.y, box.width, box.height);
        }
#endif
        const float z = spriteDepth(*asset, *pos);
        ResolvedSprite sprite{frame->texturePath, frame->textureRect, frame->sourceTileSize, asset->renderScale, pos->x, pos->y};
        if (const auto *flash = registry.get<SpriteFlashComponent>(id)) // E07: white during an evolution
            sprite.flash = flash->white;
        renderSystem.submit(asset->layer, z, sprite, RenderAnchor::CenterBottom);
    });

    // After the sprites, on a layer above them (B07).
    HealthBarRenderer::submit(renderSystem, registry, ctx_.config.battle.healthBar);
    // The aim marker, during a battle only. Through this frame's view, so it
    // sits under the mouse even while the camera moves; update's aim lags by
    // that frame (D59).
    const InputManager &input = ctx_.engine.input;
    AimMarkerRenderer::submit(renderSystem, registry, session_->player(),
                              windowToWorld(input.mousePosition(), input.windowSize(), view),
                              ctx_.config.battle.aimMarker);

    if (font_.valid())
        registry.each<TextRenderComponent, PositionComponent>(
            [&](EntityID, const TextRenderComponent &text, const PositionComponent &pos)
        {
            renderSystem.submitText(text.layer, pos.y, font_, text.text, pos.x, pos.y, text.characterSize, text.color, false);
        });

    // The player HUD (E06): screen space, bottom left; the bar without a font.
    PlayerHudRenderer::submit(renderSystem, registry, ctx_.engine.assets, session_->player(), font_,
                              ctx_.config.playerHud);
}

} // namespace pokemon_rpg
