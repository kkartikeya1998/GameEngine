#include "pokemon_rpg/domain/party/PartyService.h"

#include <algorithm>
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
using engine::Result;

namespace
{
    std::optional<LeadError> errorOf(ActionRefusal refusal)
    {
        switch (refusal)
        {
        case ActionRefusal::None:
            return std::nullopt;
        case ActionRefusal::Busy:
            return LeadError::UsingMove;
        case ActionRefusal::Hurt:
            return LeadError::Hurt;
        case ActionRefusal::Airborne:
            return LeadError::Airborne;
        }
        return std::nullopt;
    }
}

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

Result<void, LeadError> PartyService::lead(EntityID player, std::size_t index)
{
    using Led = Result<void, LeadError>;
    if (index >= others(player).size())
        return Led::Err(LeadError::NobodyThere);
    if (progression_.isEvolving())
        return Led::Err(LeadError::Evolving);
    if (const auto refused = errorOf(ActorRules::constraintsOf(registry_, player).actionStart))
        return Led::Err(*refused);
    const std::optional<CreatureRecord> before = CreatureRecord::of(registry_, player);
    if (!before)
        return Led::Err(LeadError::NobodyThere);

    const CreatureRecord next = std::exchange(registry_.get<PartyComponent>(player)->others[index], *before);
    next.putOn(registry_, player);
    const AssetHandle<Species> species = next.creature.species;
    applyForm_(player, assets_.idOf(species));
    progression_.checkAgain(player);

    events_.publish(PartyChanged{player, PartyChange::Leads, species});
    LOG_INFO(std::format("PartyService: {} (level {}) leads in place of {}", assets_.get(species).name,
                         next.creature.level, assets_.get(before->creature.species).name));
    return Led::Ok();
}

bool PartyService::move(EntityID player, std::size_t from, std::size_t to)
{
    const std::size_t count = others(player).size();
    if (from >= count || to >= count || from == to)
        return false;
    std::vector<CreatureRecord> &waiting = registry_.get<PartyComponent>(player)->others;
    const auto at = [&waiting](std::size_t index) { return waiting.begin() + static_cast<std::ptrdiff_t>(index); };
    if (from < to)
        std::rotate(at(from), at(from + 1), at(to + 1));
    else
        std::rotate(at(to), at(from), at(from + 1));
    events_.publish(PartyChanged{player, PartyChange::Moved, waiting[to].creature.species});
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
