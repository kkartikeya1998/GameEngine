#include "pokemon_rpg/domain/capture/CaptureService.h"

#include <optional>
#include <string>

#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/ecs/systems/DirectionSystem.h"
#include "engine/events/EventBus.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/inventory/InventoryService.h"
#include "pokemon_rpg/domain/items/DropService.h"
#include "pokemon_rpg/domain/party/PartyService.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/battle/BattleQuery.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/battle/WildComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallComponent.h"
#include "pokemon_rpg/ecs/capture/ThrownBallSystem.h"
#include "pokemon_rpg/ecs/graphics/CatchEffect.h"
#include "pokemon_rpg/ecs/graphics/HeadHeight.h"
#include "pokemon_rpg/ecs/interaction/DroppedComponent.h"
#include "pokemon_rpg/ecs/interaction/WorldItemComponent.h"
#include "pokemon_rpg/events/CaptureEvents.h"

namespace pokemon_rpg
{
using engine::DirectionComponent;
using engine::EntityID;
using engine::EventBus;
using engine::PositionComponent;
using engine::PrefabLibrary;
using engine::Registry;
using engine::Vec2f;

namespace
{
    // Whether the ball keeps who it hit: always. A capture rate goes here.
    bool keeps(const CreatureRecord &) { return true; }
}

CaptureService::CaptureService(Registry &registry, InventoryService &inventory, PartyService &party,
                               BattleDirector &battles, const PrefabLibrary &prefabs, EventBus &events,
                               const GameConfig &config)
    : registry_(registry), inventory_(inventory), party_(party), battles_(battles), prefabs_(prefabs), events_(events),
      config_(config)
{
}

bool CaptureService::throwBall(EntityID thrower, Vec2f aim)
{
    const std::string &item = config_.capture.item;
    if (!config_.capture.enabled() || !registry_.has<PositionComponent>(thrower))
        return false;
    const ActionRefusal refusal = ActorRules::constraintsOf(registry_, thrower).actionStart;
    if (refusal == ActionRefusal::Busy || refusal == ActionRefusal::Hurt)
        return false;
    if (!registry_.collect<ThrownBallComponent>().empty())
        return false;
    if (inventory_.count(thrower, item) < 1)
    {
        events_.publish(ThrowRefused{thrower, ThrowRefusal::NoBall});
        return false;
    }
    if (party_.isFull(thrower))
    {
        events_.publish(ThrowRefused{thrower, ThrowRefusal::TeamFull});
        return false;
    }

    const ThrownBallComponent ball =
        ThrownBallSystem::launch(registry_, thrower, aim, config_.capture, config_.tileSize);
    const auto spawned = prefabs_.spawn(registry_, DropService::prefabOf(item), ball.from);
    if (!spawned.ok())
    {
        LOG_WARNING("CaptureService: " + spawned.error().toString()); // checkCapture lets none through
        return false;
    }
    (void)inventory_.take(thrower, item, 1); // it holds one: counted above
    registry_.add<ThrownBallComponent>(spawned.value(), ball);
    registry_.add<DroppedComponent>(spawned.value());

    if (auto *direction = registry_.get<DirectionComponent>(thrower); direction && ball.to != ball.from)
        direction->facing = engine::DirectionSystem::facingOf(ball.to.x - ball.from.x, ball.to.y - ball.from.y);
    return true;
}

bool CaptureService::tryCatch(EntityID ball, EntityID target)
{
    auto *thrown = registry_.get<ThrownBallComponent>(ball);
    const auto *ballAt = registry_.get<PositionComponent>(ball);
    const auto *targetAt = registry_.get<PositionComponent>(target);
    if (!thrown || !ballAt || !targetAt || !registry_.has<WildComponent>(target) ||
        registry_.has<TeamComponent>(target))
        return false;
    const bool fights = BattleQuery::inBattle(registry_, target);
    if (fights && !battles_.canWithdraw(target))
        return false;
    const std::optional<CreatureRecord> record = CreatureRecord::of(registry_, target);
    if (!record || !keeps(*record) || !party_.add(thrown->thrower, *record))
        return false;

    const float seconds = config_.capture.flash;
    const float half = ThrownBallSystem::kSizeTiles * config_.tileSize / 2.f;
    events_.publish(PokemonCaught{thrown->thrower, target, record->creature.species, Vec2f{targetAt->x, targetAt->y},
                                  drawnHeadHeight(registry_, target)});
    thrown->hold = seconds;
    thrown->caught = true;
    registry_.remove<WorldItemComponent>(ball);
    registry_.remove<DroppedComponent>(ball);
    CatchEffect::spawn(registry_, target, Vec2f{ballAt->x, ballAt->y - thrown->z - half}, seconds);
    if (fights)
        battles_.withdraw(target); // after the picture: it puts a dash back, and the ball hit it here
    registry_.destroy(target);
    return true;
}

} // namespace pokemon_rpg
