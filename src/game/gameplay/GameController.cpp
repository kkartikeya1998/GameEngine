#include "game/gameplay/GameController.h"
#include "engine/logging/Logger.h"
#include "game/ecs/factories/GameEntityFactory.h"
#include "game/core/GameConfig.h"
#include "game/core/Random.h"
#include "game/ecs/movement/MovementSystem.h"
#include "game/ecs/collision/CollisionSystem.h"
#include "engine/ecs/systems/AnimationSystem.h"
#include "engine/ecs/systems/DirectionSystem.h"
#include "game/ecs/interaction/InteractionSystem.h"
#include "game/ecs/interaction/ItemPickupSystem.h"
#include "game/ecs/animation/MovementAnimationSystem.h"
#include "game/ecs/tbd/LifetimeSystem.h"
#include "game/ecs/animation/FloatingTextSystem.h"
#include "game/ecs/npc/CreatureAISystem.h"
#include "game/ecs/npc/WanderAIComponent.h"
#include "game/ecs/interaction/WorldItemComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "game/ecs/movement/FreeMovementComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "game/ecs/movement/MovementStateComponent.h"

GameController::GameController(int startMapId, int playerX, int playerY, const AssetDatabase &assets,
                               EventQueue<GameEvent> &events, const GameConfig &config, Random &random)
    : assets_(assets), events_(events), config_(config), random_(random),
      entityFactory_(makeGameEntityFactory(assets)), world_(assets, entityFactory_, config),
      inventory_(world_.registry(), assets, events, config.tileSize)
{
    world_.loadMap(startMapId, random_);
    playerId_ = makePlayer(world_.registry(), entityFactory_, static_cast<float>(playerX), static_cast<float>(playerY),
                           config_.playerSpeed, config_.playerSprintMultiplier);
}

bool GameController::isPositionBlockedFor(EntityID id, const AABB &box)
{
    return CollisionSystem::isAreaBlocked(world_.registry(), box, id);
}

void GameController::update(float dt, const PlayerControlComponent &input)
{
    MovementSystem::update(world_.registry(), playerId_, world_.getActiveMap(), dt,
                           [this](const AABB &box) { return isPositionBlockedFor(playerId_, box); }, &input);

    checkItemPickups();
    InteractionSystem::Update(world_.registry(), playerId_, events_, input);

    CreatureAISystem::update(world_.registry(), config_, random_, dt);

    // Runs once, after both player and AI velocities are finalized for
    // this frame, so it resolves full 8-way facing for everyone —
    // including diagonal wander movement — instead of running too early
    // and being overwritten (or missing AI velocity entirely).
    DirectionSystem::update(world_.registry());

    for (EntityID id : world_.registry().view<WanderAIComponent>())
    {
        MovementSystem::update(world_.registry(), id, world_.getActiveMap(), dt,
                               [this, id](const AABB &box) { return isPositionBlockedFor(id, box); });
    }

    MovementAnimationSystem::update(world_.registry());
    FloatingTextSystem::update(world_.registry());
    LifetimeSystem::update(world_.registry(), dt);
}

ItemGrantFn GameController::itemGrant()
{
    return [this](EntityID owner, const std::string &itemId, int quantity)
    {
        Result<int, InventoryError> granted = inventory_.grant(owner, itemId, quantity);
        if (!granted)
            LOG_DEBUG("GameController: grant refused — " + granted.error().toString());
        return granted.ok();
    };
}

void GameController::changeMap(int mapId, float newX, float newY)
{
    world_.loadMap(mapId, random_);
    playerId_ = makePlayer(world_.registry(), entityFactory_, newX, newY, config_.playerSpeed,
                           config_.playerSprintMultiplier);
}

void GameController::checkItemPickups()
{
    auto *playerPos = world_.registry().get<PositionComponent>(playerId_);
    if (!playerPos)
        return;
    auto *playerCol = world_.registry().get<CollisionComponent>(playerId_);
    AABB playerBox = playerCol ? playerCol->resolve(playerPos->x, playerPos->y)
                               : AABB{playerPos->x, playerPos->y, 0.f, 0.f};

    const ItemGrantFn grant = itemGrant();
    for (EntityID id : world_.registry().view<WorldItemComponent, PositionComponent>())
    {
        auto *itemPos = world_.registry().get<PositionComponent>(id);
        auto *itemCol = world_.registry().get<CollisionComponent>(id);
        AABB itemBox = itemCol ? itemCol->resolve(itemPos->x, itemPos->y)
                               : AABB{itemPos->x, itemPos->y, config_.tileSize, config_.tileSize};

        if (playerBox.intersects(itemBox))
            ItemPickupSystem::pickup(world_.registry(), grant, playerId_, id);
    }
}