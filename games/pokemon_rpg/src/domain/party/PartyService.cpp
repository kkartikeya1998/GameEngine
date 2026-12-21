#include "pokemon_rpg/domain/party/PartyService.h"

#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/domain/progression/ProgressionService.h"
#include "pokemon_rpg/ecs/actor/ActorRules.h"
#include "pokemon_rpg/ecs/player/PartyComponent.h"
#include "pokemon_rpg/events/PartyEvents.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::AssetHandle;
using engine::EntityID;
using engine::EventBus;
using engine::Registry;

PartyService::PartyService(Registry &registry, ProgressionService &progression, const AssetDatabase &assets,
                           EventBus &events, FormApplyFn applyForm)
    : registry_(registry), progression_(progression), assets_(assets), events_(events), applyForm_(std::move(applyForm))
{
}

std::span<const CreatureRecord> PartyService::others(EntityID player) const
{
    const auto *party = std::as_const(registry_).get<PartyComponent>(player);
    return party ? std::span<const CreatureRecord>(party->others) : std::span<const CreatureRecord>{};
}

bool PartyService::add(EntityID player, CreatureRecord member)
{
    if (!registry_.alive(player) || !registry_.has<CreatureComponent>(player) || !member.creature.species.valid() ||
        isFull(player))
        return false;
    const CreatureComponent joined = member.creature;
    auto *party = registry_.get<PartyComponent>(player);
    if (!party)
        party = &registry_.add<PartyComponent>(player);
    party->others.push_back(std::move(member));
    events_.publish(PartyChanged{player, PartyChange::Joined, joined.species});
    LOG_INFO(std::format("PartyService: {} (level {}) joined, {} of {}", assets_.get(joined.species).name, joined.level,
                         size(player), kMaxSize));
    return true;
}

bool PartyService::lead(EntityID player, std::size_t index)
{
    if (index >= others(player).size() || progression_.isEvolving() ||
        !ActorRules::constraintsOf(registry_, player).canStartAction())
        return false;
    const std::optional<CreatureRecord> before = CreatureRecord::of(registry_, player);
    if (!before)
        return false;

    const CreatureRecord next = std::exchange(registry_.get<PartyComponent>(player)->others[index], *before);
    next.putOn(registry_, player);
    const AssetHandle<Species> species = next.creature.species;
    applyForm_(player, assets_.idOf(species));
    progression_.checkAgain(player);

    events_.publish(PartyChanged{player, PartyChange::Leads, species});
    LOG_INFO(std::format("PartyService: {} (level {}) leads in place of {}", assets_.get(species).name,
                         next.creature.level, assets_.get(before->creature.species).name));
    return true;
}

bool PartyService::release(EntityID player, std::size_t index)
{
    if (index >= others(player).size())
        return false;
    std::vector<CreatureRecord> &waiting = registry_.get<PartyComponent>(player)->others;
    const AssetHandle<Species> species = waiting[index].creature.species;
    waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(index));
    events_.publish(PartyChanged{player, PartyChange::Released, species});
    LOG_INFO(std::format("PartyService: {} was released, {} of {}", assets_.get(species).name, size(player), kMaxSize));
    return true;
}

} // namespace pokemon_rpg
