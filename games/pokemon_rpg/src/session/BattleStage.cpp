#include "pokemon_rpg/session/BattleStage.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/systems/DirectionSystem.h"
#include "engine/logging/Logger.h"
#include "engine/math/AABB.h"
#include "engine/math/Rect.h"
#include "pokemon_rpg/domain/battle/BattleArea.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/domain/health/HealthService.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/TeamComponent.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/npc/NpcComponent.h"
#include "pokemon_rpg/ecs/presence/AwayComponent.h"
#include "pokemon_rpg/ecs/presence/Presence.h"
#include "pokemon_rpg/session/BattleBounds.h"
#include "pokemon_rpg/session/SessionContent.h"
#include "pokemon_rpg/session/SessionSpatial.h"
#include "pokemon_rpg/world/INavigationQuery.h"
#include "pokemon_rpg/world/SpatialIndex.h"

namespace pokemon_rpg
{
using engine::AABB;
using engine::ComponentDefs;
using engine::Direction;
using engine::DirectionComponent;
using engine::EntityID;
using engine::PositionComponent;
using engine::Registry;
using engine::Vec2f;

namespace
{
    // How far from their old place someone may come back if it is taken, in
    // tiles: room to stand beside whoever is there.
    constexpr float kReturnTiles = 2.f;

    template <typename T>
    std::optional<T> copyOf(const Registry &registry, EntityID id)
    {
        const T *component = registry.get<T>(id);
        return component ? std::optional<T>(*component) : std::nullopt;
    }

    // The way `by` points, as DirectionSystem turns a velocity.
    Direction directionOf(Vec2f by)
    {
        float degrees = std::atan2(by.y, by.x) * (180.f / 3.14159265f);
        if (degrees < 0.f)
            degrees += 360.f;
        return engine::DirectionSystem::kOctant[static_cast<std::size_t>((degrees + 22.5f) / 45.f) % 8];
    }
}

BattleStage::BattleStage(Registry &registry, SpatialIndex &spatial, const INavigationQuery &navigation,
                         BattleBounds &bounds, HealthService &health, const SessionContent &content, float tileSize)
    : registry_(registry), spatial_(spatial), navigation_(navigation), bounds_(bounds), health_(health),
      content_(content), tileSize_(tileSize)
{
}

std::vector<EntityID> BattleStage::makeParty(EntityID leader)
{
    std::vector<EntityID> party{leader};
    const auto *interactable = registry_.get<InteractableComponent>(leader);
    const auto team = interactable ? content_.teams.find(interactable->targetKey) : content_.teams.end();
    if (team == content_.teams.end())
    {
        LOG_WARNING(std::format("BattleStage: entity {} leads no team of the content: it fights alone", leader.index));
        return party;
    }
    const auto *position = registry_.get<PositionComponent>(leader);
    const Vec2f at = position ? Vec2f{position->x, position->y} : Vec2f{}; // only until bringIn places it
    for (const ComponentDefs &member : team->second)
    {
        const EntityID id = content_.prefabs.spawn(registry_, member, at);
        made_.push_back(id);
        party.push_back(id);
        // SessionContent::load checked both: a member is a creature, and its species has a form.
        content_.prefabs.apply(registry_, id, content_.forms.at(member.find<CreatureDef>()->species));
        Presence::leave(registry_, spatial_, id);
    }
    LOG_DEBUG(std::format("BattleStage: {} made for the team of entity {}", team->second.size(), leader.index));
    return party;
}

void BattleStage::enter(const BattleSetup &setup)
{
    if (!setup.venue)
        return;
    playerSide_ = {setup.player};
    std::vector<EntityID> fighters = playerSide_;
    fighters.insert(fighters.end(), setup.opponents.begin(), setup.opponents.end());
    sendBystandersAway(setup.venue->area, fighters);

    // All of them leave first, so that nobody's old place is in the way of
    // another's new one. Who was made for the battle is away already, with no place to keep.
    for (EntityID id : fighters)
    {
        const auto *position = registry_.get<PositionComponent>(id);
        if (!position)
            continue;
        stood_.push_back(Stood{id, *position, copyOf<DirectionComponent>(registry_, id),
                               copyOf<ElevationComponent>(registry_, id)});
        Presence::leave(registry_, spatial_, id);
    }

    // Before anyone appears: a free spot must be inside for who fights.
    bounds_.area = setup.venue->area;
    bounds_.fighters = std::move(fighters);

    for (EntityID id : playerSide_)
        appear(id, setup.venue->playerPlace);
    const std::size_t count = std::min(std::max<std::size_t>(setup.atOnce, 1), setup.opponents.size());
    const std::vector<EntityID> opponents(setup.opponents.begin(),
                                          setup.opponents.begin() + static_cast<std::ptrdiff_t>(count));
    for (EntityID id : opponents)
        appear(id, setup.venue->opponentPlace);
    for (EntityID id : playerSide_)
        face(id, opponents);
    for (EntityID id : opponents)
        face(id, playerSide_);
    LOG_DEBUG(std::format("BattleStage: the field is set, {} bystander(s) away", bystanders_.size()));
}

void BattleStage::sendBystandersAway(const BattleArea &area, const std::vector<EntityID> &fighters)
{
    for (EntityID id : registry_.collect<PositionComponent>()) // a snapshot: leave removes positions
    {
        if (!registry_.has<CreatureComponent>(id) && !registry_.has<NpcComponent>(id))
            continue;
        if (std::ranges::find(fighters, id) != fighters.end())
            continue;
        const auto &position = *registry_.get<PositionComponent>(id);
        const AABB box =
            SessionSpatial::boxOf(registry_, id, tileSize_).value_or(AABB{position.x, position.y, 0.f, 0.f});
        if (!area.overlapsBox(box))
            continue;
        Presence::leave(registry_, spatial_, id);
        bystanders_.push_back(id);
    }
}

void BattleStage::bringIn(EntityID opponent, Vec2f place)
{
    appear(opponent, place);
    face(opponent, playerSide_);
}

void BattleStage::takeOut(EntityID opponent)
{
    Presence::leave(registry_, spatial_, opponent);
}

void BattleStage::appear(EntityID id, Vec2f place)
{
    Presence::leave(registry_, spatial_, id); // nothing if it is away already
    auto *away = registry_.get<AwayComponent>(id);
    if (!away)
        return; // it stopped existing
    away->position = PositionComponent{place.x, place.y};
    if (auto *elevation = registry_.get<ElevationComponent>(id))
        *elevation = ElevationComponent{}; // its jump, or the rock it stood on, stays behind; a flyer rises again
    const float anywhere = bounds_.area ? 2.f * std::max(bounds_.area->halfSize.x, bounds_.area->halfSize.y) : tileSize_;
    Presence::comeBack(registry_, spatial_, navigation_, id, anywhere);
}

void BattleStage::face(EntityID id, const std::vector<EntityID> &others)
{
    const auto *from = registry_.get<PositionComponent>(id);
    auto *direction = registry_.get<DirectionComponent>(id);
    if (!from || !direction)
        return;
    Vec2f nearest;
    float nearestSquared = 0.f; // none yet
    for (EntityID other : others)
    {
        const auto *to = registry_.get<PositionComponent>(other);
        if (!to)
            continue;
        const Vec2f by{to->x - from->x, to->y - from->y};
        const float squared = by.x * by.x + by.y * by.y;
        if (squared > 0.f && (nearestSquared == 0.f || squared < nearestSquared))
        {
            nearest = by;
            nearestSquared = squared;
        }
    }
    if (nearestSquared > 0.f)
        direction->facing = directionOf(nearest);
}

void BattleStage::leave()
{
    // First: with the edge still there, everyone who comes back would be
    // pushed across it.
    bounds_ = BattleBounds{};

    for (EntityID id : made_)
    {
        spatial_.remove(id); // destroy doesn't: it would block its spot for who comes back next
        if (registry_.alive(id))
            registry_.destroy(id);
    }

    // All of them leave the field before the first is back, as in enter.
    for (const Stood &stood : stood_)
        Presence::leave(registry_, spatial_, stood.id);
    for (const Stood &stood : stood_)
    {
        auto *away = registry_.get<AwayComponent>(stood.id); // beaten or not, it is by now
        if (!away)
            continue; // it stopped existing: a wild one was beaten
        away->position = stood.position;
        if (auto *direction = registry_.get<DirectionComponent>(stood.id); direction && stood.direction)
            *direction = *stood.direction;
        if (auto *elevation = registry_.get<ElevationComponent>(stood.id); elevation && stood.elevation)
            *elevation = *stood.elevation;
        Presence::comeBack(registry_, spatial_, navigation_, stood.id, kReturnTiles * tileSize_);
        if (registry_.has<TeamComponent>(stood.id))
            health_.restore(stood.id);
    }

    // Last: whoever wandered or stood here makes room for the two sides.
    for (EntityID id : bystanders_)
        Presence::comeBack(registry_, spatial_, navigation_, id, kReturnTiles * tileSize_);

    forget(); // all of it is done
}

void BattleStage::forget()
{
    bounds_ = BattleBounds{};
    made_.clear();
    stood_.clear();
    bystanders_.clear();
    playerSide_.clear();
}

} // namespace pokemon_rpg
