#include <iterator>
#include <utility>

#include "engine/input/InputManager.h"

#include "engine/render/Culling.h"
#include "engine/render/RenderSystem.h"

#include "game/state/GameplayState.h"
#include "game/core/ContentManifest.h"
#include "game/session/GameSession.h"
#include "game/state/GameplayBindings.h"
#include "game/state/StateFactory.h"

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "game/ecs/graphics/SpriteDepth.h"
#include "game/ecs/graphics/TextRenderComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/CameraComponent.h"
#include "engine/logging/Logger.h"
#include "game/core/GameConfig.h"

namespace
{
    // The session's start map. The spawn is the map's "spawn" or kFallbackSpawn (D23).
    constexpr int kStartMapId = 1;

#ifdef ENGINE_DEBUG
    // The F5 binding cycles these maps to exercise GameSession::requestMapChange. Map 3
    // (steam_caves) is left out: it references content that isn't loaded.
    constexpr int kDebugMapCycle[] = {1, 2};

    int nextDebugMap(int current)
    {
        const std::size_t count = std::size(kDebugMapCycle);
        for (std::size_t i = 0; i < count; ++i)
            if (kDebugMapCycle[i] == current)
                return kDebugMapCycle[(i + 1) % count];
        return kDebugMapCycle[0];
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

void GameplayState::OnEnter()
{
    LOG_INFO("Entering State");
    // Map/player load happens on entering gameplay, not at app boot. The
    // session's constructor loads the map and spawns the player and camera.
    session_ = std::make_unique<GameSession>(
        SessionDeps{ctx_.engine.assets, ctx_.events, ctx_.config, ctx_.random, presenter_, ctx_.content.maps},
        kStartMapId);

    // The cache owns the font (loaded once per process); popups submit its handle.
    if (!fontPath_.empty())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
}

void GameplayState::OnExit()
{
    LOG_INFO("Exiting state");
    session_.reset();
}

void GameplayState::Update(const FrameTime &frameTime)
{
    LOG_TRACE("Updating State");
    if (!session_)
        return;

    const GameplayIntent intent = bindings_.poll(ctx_.engine.input);
    if (intent.openPause)
    {
        ctx_.engine.states.Push(StateFactory::MakePause(ctx_));
        return;
    }
    if (intent.openInventory)
    {
        ctx_.engine.states.Push(StateFactory::MakeInventory(ctx_, session_->inventory(), session_->player()));
        return;
    }

#ifdef ENGINE_DEBUG
    if (intent.cycleDebugMap)
        session_->requestMapChange(nextDebugMap(session_->mapId())); // applied at the end of this tick
#endif

    session_->tick(frameTime, intent.control);
}

void GameplayState::Render(RenderSystem &renderSystem, const FrameTime &)
{
    if (!session_)
        return;

    const Registry &registry = std::as_const(*session_).world().registry(); // render only reads

    CameraView view; // no camera: every tile is submitted
    if (const auto *cam = registry.get<CameraComponent>(session_->camera()))
    {
        view = CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight};
        renderSystem.SetCameraView(view);
    }

    const Map &map = session_->activeMap();

    // Only the tiles in the camera view, plus one tile around it (D36).
    const Culling::TileRange tiles =
        Culling::visibleTiles(view, ctx_.config.tileSize, map.getWidth(), map.getHeight());
    for (int y = tiles.y0; y < tiles.y1; ++y)
    {
        for (int x = tiles.x0; x < tiles.x1; ++x)
        {
            const auto &tile = map.tile_at(x, y);
            const auto &asset = tile.getSpriteAsset();
            const auto &frame = tile.getSpriteFrame();
            renderSystem.submitTile(x, y, TileDrawInfo{frame.name, asset.renderScale, asset.layer, asset.z});
        }
    }

    registry.each<SpriteAssetComponent, SpriteFrameComponent, PositionComponent>(
        [&](EntityID id, const SpriteAssetComponent &assetRef, const SpriteFrameComponent &frameRef,
            const PositionComponent &posRef)
    {
        const auto *asset = &assetRef;
        const auto *frame = &frameRef;
        const auto *pos = &posRef;
        const auto *collision = registry.get<CollisionComponent>(id);

#ifdef ENGINE_DEBUG
        if (collision)
        {
            const AABB box = collision->resolve(pos->x, pos->y);
            renderSystem.submitDebugRect(box.x, box.y, box.width, box.height);
        }
#endif
        const float z = spriteDepth(*asset, *pos, collision);
        ResolvedSprite sprite{frame->texturePath, frame->textureRect, frame->sourceTileSize, asset->renderScale, pos->x, pos->y};
        renderSystem.submit(asset->layer, z, sprite, RenderAnchor::CenterBottom);
    });

    if (font_.valid())
        registry.each<TextRenderComponent, PositionComponent>(
            [&](EntityID, const TextRenderComponent &text, const PositionComponent &pos)
        {
            renderSystem.submitText(text.layer, pos.y, font_, text.text, pos.x, pos.y, text.characterSize, text.color, false);
        });
}