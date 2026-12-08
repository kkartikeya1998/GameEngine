#include <iterator>

#include "engine/input/InputManager.h"

#include "engine/render/RenderSystem.h"

#include "game/state/GameplayState.h"
#include "game/core/ContentManifest.h"
#include "game/session/GameSession.h"
#include "game/state/GameplayCommands.h"
#include "game/state/StateFactory.h"

#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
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
    // F5 cycles these maps to exercise GameSession::requestMapChange. Map 3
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
      presenter_(ctx)
{
    LOG_INFO("Creating state");

    auto up = std::make_shared<MoveCommand>(sf::Vector2f{0.f, -1.f});
    auto down = std::make_shared<MoveCommand>(sf::Vector2f{0.f, 1.f});
    auto left = std::make_shared<MoveCommand>(sf::Vector2f{-1.f, 0.f});
    auto right = std::make_shared<MoveCommand>(sf::Vector2f{1.f, 0.f});
    auto sprint = std::make_shared<SprintCommand>();
    auto jump = std::make_shared<JumpCommand>();
    auto interact = std::make_shared<InteractCommand>();

    bindings_.bind(Key::W, up);
    bindings_.bind(Key::Up, up);
    bindings_.bind(Key::S, down);
    bindings_.bind(Key::Down, down);
    bindings_.bind(Key::A, left);
    bindings_.bind(Key::Left, left);
    bindings_.bind(Key::D, right);
    bindings_.bind(Key::Right, right);
    bindings_.bind(Key::LShift, sprint);
    bindings_.bind(Key::Space, jump, TriggerMode::Press);
    bindings_.bind(Key::E, interact, TriggerMode::Press);
}

void GameplayState::OnEnter()
{
    LOG_INFO("Entering State");
    // Map/player load happens on entering gameplay, not at app boot. The
    // session's constructor loads the map and spawns the player and camera.
    session_ = std::make_unique<GameSession>(
        SessionDeps{ctx_.engine.assets, ctx_.events, ctx_.config, ctx_.random, presenter_, ctx_.content.maps},
        kStartMapId);

    // The cache owns the font (loaded once per process) and outlives every
    // state, so the popups' queued text can borrow it until endFrame.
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
    if (ctx_.engine.input.WasKeyPressed(Key::Escape))
    {
        ctx_.engine.states.Push(StateFactory::MakePause(ctx_));
        return;
    }
    if (ctx_.engine.input.WasKeyPressed(Key::I))
    {
        ctx_.engine.states.Push(StateFactory::MakeInventory(ctx_, session_->inventory(), session_->player()));
        return;
    }

#ifdef ENGINE_DEBUG
    if (ctx_.engine.input.WasKeyPressed(Key::F5))
        session_->requestMapChange(nextDebugMap(session_->mapId())); // applied at the end of this tick
#endif

    const PlayerControlComponent input = bindings_.poll(ctx_.engine.input);
    session_->tick(frameTime, input);
}

void GameplayState::Render(RenderSystem &renderSystem, const FrameTime &)
{
    if (!session_)
        return;

    Registry &registry = session_->world().registry();

    if (const auto *cam = registry.get<CameraComponent>(session_->camera()))
        renderSystem.SetCameraView(CameraView{cam->centerX, cam->centerY, cam->viewWidth, cam->viewHeight});

    const Map &map = session_->activeMap();

    for (int y = 0; y < map.getHeight(); ++y)
    {
        for (int x = 0; x < map.getWidth(); ++x)
        {
            const auto &tile = map.tile_at(x, y);
            const auto &asset = tile.getSpriteAsset();
            const auto &frame = tile.getSpriteFrame();
            renderSystem.submitTile(x, y, TileDrawInfo{frame.name, asset.renderScale, asset.layer, asset.z});
        }
    }

    for (EntityID id : registry.view<SpriteAssetComponent, SpriteFrameComponent, PositionComponent>())
    {
        const auto *asset = registry.get<SpriteAssetComponent>(id);
        const auto *frame = registry.get<SpriteFrameComponent>(id);
        const auto *pos = registry.get<PositionComponent>(id);
        const auto *collision = registry.get<CollisionComponent>(id);

        float z = static_cast<float>(pos->y);
        if (collision)
        {
            AABB box = collision->resolve(pos->x, pos->y);
            z = box.y + box.height;

#ifdef ENGINE_DEBUG
            renderSystem.submitDebugRect(box.x, box.y, box.width, box.height);
#endif
        }
        ResolvedSprite sprite{frame->texturePath, frame->textureRect, frame->sourceTileSize, asset->renderScale, pos->x, pos->y};
        renderSystem.submit(asset->layer, z, sprite, RenderAnchor::CenterBottom);
    }

    if (font_.valid())
        for (EntityID id : registry.view<TextRenderComponent, PositionComponent>())
        {
            const auto *text = registry.get<TextRenderComponent>(id);
            const auto *pos = registry.get<PositionComponent>(id);
            renderSystem.submitText(text->layer, pos->y, ctx_.engine.resources.get(font_), text->text, pos->x, pos->y, text->characterSize, text->color, false);
        }
}