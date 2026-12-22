#include "pokemon_rpg/domain/party/PartyService.h"

#include <algorithm>
#include <format>
#include <numeric>
#include <optional>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/events/EventBus.h"
#include "engine/logging/Logger.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/domain/health/HealthService.h"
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

PartyService::PartyService(Registry &registry, HealthService &health, ProgressionService &progression,
                           const AssetDatabase &assets, EventBus &events, FormApplyFn applyForm)
    : registry_(registry), health_(health), progression_(progression), assets_(assets), events_(events), applyForm_(std::move(applyForm))
{
}

std::span<const CreatureRecord> PartyService::others(EntityID player) const
{
    const auto *party = std::as_const(registry_).get<PartyComponent>(player);
    return party ? std::span<const CreatureRecord>(party->others) : std::span<const CreatureRecord>{};
}

std::size_t PartyService::ableToFight(EntityID player) const
{
    const auto *health = std::as_const(registry_).get<HealthComponent>(player);
    const auto waiting = std::ranges::count_if(others(player), [](const CreatureRecord &other)
                                               { return other.health.currentHP > 0; });
    return static_cast<std::size_t>(waiting) + (health && health->currentHP > 0 ? 1 : 0);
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
    if (isAnotherOut())
        return Led::Err(LeadError::InBattle);
    if (progression_.isEvolving())
        return Led::Err(LeadError::Evolving);
    if (const auto refused = errorOf(ActorRules::constraintsOf(registry_, player).actionStart))
        return Led::Err(*refused);
    return changePlaces(player, index) ? Led::Ok() : Led::Err(LeadError::NobodyThere);
}

bool PartyService::changePlaces(EntityID player, std::size_t index)
{
    const std::optional<CreatureRecord> before = CreatureRecord::of(registry_, player);
    if (!before || index >= others(player).size())
        return false;

    const CreatureRecord next = std::exchange(registry_.get<PartyComponent>(player)->others[index], *before);
    become(player, next, *before);
    return true;
}

void PartyService::become(EntityID player, const CreatureRecord &next, const CreatureRecord &before)
{
    next.putOn(registry_, player);
    const AssetHandle<Species> species = next.creature.species;
    applyForm_(player, assets_.idOf(species));
    progression_.checkAgain(player);

    events_.publish(PartyChanged{player, PartyChange::Leads, species});
    LOG_INFO(std::format("PartyService: {} (level {}) leads in place of {}", assets_.get(species).name,
                         next.creature.level, assets_.get(before.creature.species).name));
}

std::optional<std::size_t> PartyService::nextAble(EntityID player) const
{
    const std::span<const CreatureRecord> waiting = others(player);
    const auto next = std::ranges::find_if(waiting, [](const CreatureRecord &other)
                                           { return other.health.currentHP > 0; });
    if (next == waiting.end())
        return std::nullopt;
    return static_cast<std::size_t>(next - waiting.begin());
}

bool PartyService::canSendOut(EntityID player) const
{
    return nextAble(player).has_value() && CreatureRecord::of(registry_, player).has_value();
}

std::optional<AssetHandle<Species>> PartyService::sendOut(EntityID player)
{
    const std::optional<std::size_t> next = nextAble(player);
    return next ? bringOut(player, *next) : std::nullopt;
}

std::optional<AssetHandle<Species>> PartyService::switchTo(EntityID player, std::size_t place)
{
    const std::optional<std::size_t> index = indexOfPlace(player, place);
    if (!index || others(player)[*index].health.currentHP <= 0)
        return std::nullopt;
    return bringOut(player, *index);
}

std::optional<AssetHandle<Species>> PartyService::bringOut(EntityID player, std::size_t index)
{
    if (!changePlaces(player, index))
        return std::nullopt;
    if (!sentOut_.empty() && sentOut_.back() == index)
        sentOut_.pop_back(); // the same two changed back
    else
        sentOut_.push_back(index);
    return registry_.get<CreatureComponent>(player)->species;
}

std::optional<std::size_t> PartyService::indexOfPlace(EntityID player, std::size_t place) const
{
    // Who is where now, by their places before the battle: the one that is out first.
    std::vector<std::size_t> now(size(player));
    std::iota(now.begin(), now.end(), std::size_t{0});
    for (const std::size_t index : sentOut_)
        std::swap(now[0], now[index + 1]); // nobody leaves a team meanwhile (release)
    const auto at = std::ranges::find(now, place);
    if (at == now.end() || at == now.begin())
        return std::nullopt;
    return static_cast<std::size_t>(at - now.begin()) - 1;
}

void PartyService::recover(EntityID player, bool lost)
{
    if (!registry_.alive(player))
        return;
    if (lost)
        health_.restore(player);
    else if (const auto *health = registry_.get<HealthComponent>(player); health && health->currentHP <= 0)
        (void)health_.heal(player, 1);
    // HealthService knows entities only; a record's HP is the team's own (D216).
    if (auto *party = registry_.get<PartyComponent>(player))
        for (CreatureRecord &other : party->others)
            other.health.currentHP = lost ? other.health.maxHP : std::max(other.health.currentHP, 1);
}

void PartyService::backInOrder(EntityID player)
{
    const std::vector<std::size_t> places = std::exchange(sentOut_, {});
    if (places.empty() || !registry_.alive(player))
        return;
    auto *party = registry_.get<PartyComponent>(player);
    const std::optional<CreatureRecord> before = CreatureRecord::of(registry_, player);
    if (!party || !before)
        return;
    // Among the records first, so that the player changes its look once, however many came in.
    CreatureRecord leads = *before;
    for (const std::size_t index : std::views::reverse(places))
        std::swap(leads, party->others[index]); // nobody leaves a team meanwhile (release)
    become(player, leads, *before);
}

bool PartyService::move(EntityID player, std::size_t from, std::size_t to)
{
    const std::size_t count = others(player).size();
    if (from >= count || to >= count || from == to || isAnotherOut())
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
    if (index >= others(player).size() || isAnotherOut())
        return false;
    std::vector<CreatureRecord> &waiting = registry_.get<PartyComponent>(player)->others;
    const AssetHandle<Species> species = waiting[index].creature.species;
    waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(index));
    events_.publish(PartyChanged{player, PartyChange::Released, species});
    LOG_INFO(std::format("PartyService: {} was released, {} of {}", assets_.get(species).name, size(player), kMaxSize));
    return true;
}

} // namespace pokemon_rpg
