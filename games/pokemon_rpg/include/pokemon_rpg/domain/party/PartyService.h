#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "engine/ecs/EntityID.h"
#include "engine/utility/Result.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"

namespace engine { class AssetDatabase; }
namespace engine { class EventBus; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class ProgressionService;

// Why another can't lead now (PartyService::lead, GameSession::changeLeader).
enum class LeadError : std::uint8_t
{
    NobodyThere, // no one waits at that index, or the player is no creature
    Evolving,    // an evolution plays
    UsingMove,   // the leader uses a move
    Hurt,        // it was just hit
    Airborne,    // it is in a jump
    InBattle,    // a battle runs (only GameSession knows)
    InScript,    // a script runs (only GameSession knows)
};

// ---------------------------------------------------------------------------
// PartyService — the only code that changes the player's team (wild_pokemon
// WP07, D215, D216). The player's entity is the Pokemon that leads; the others
// are records in its PartyComponent. `index` counts those who wait, from 0.
//
// Commands take effect at once and publish PartyChanged; one that can't be done
// changes nothing and returns false, lead why.
//
// Owned by GameSession, after progression_. Registry is the session's World's
// and ProgressionService the session's, both declared before it; the
// AssetDatabase and EventBus are PokemonGame's and outlive every session.
// applyForm is bound by GameSession to its own content.
// ---------------------------------------------------------------------------
class PartyService
{
public:
    static constexpr std::size_t kMaxSize = 6; // with the one that leads (D215)

    PartyService(engine::Registry &registry, ProgressionService &progression, const engine::AssetDatabase &assets,
                 engine::EventBus &events, FormApplyFn applyForm);

    // Those who wait. Valid until the team changes, or a PartyComponent is added or removed.
    std::span<const CreatureRecord> others(engine::EntityID player) const;
    // The one that leads, as it is now; nothing if `player` is no creature.
    std::optional<CreatureRecord> leader(engine::EntityID player) const { return CreatureRecord::of(registry_, player); }
    // With the one that leads.
    std::size_t size(engine::EntityID player) const { return others(player).size() + 1; }
    bool isFull(engine::EntityID player) const { return size(player) >= kMaxSize; }

    // `member` waits, behind the others. Not if the team is full, `member` has no
    // species or `player` is no creature.
    [[nodiscard]] bool add(engine::EntityID player, CreatureRecord member);

    // The player becomes the Pokemon at `index`: its species, level, exp, stats, HP,
    // moves and look; the one it was waits in that place. The entity stays the
    // same and keeps what isn't the Pokemon's: inventory, position, direction. A
    // larger body is moved out of what it overlaps (FormApplyFn). An evolution
    // that waited for the old one is dropped, and it is asked again whether the
    // new one can evolve (ProgressionService::checkAgain).
    //
    // Not in a jump, in a move, hurt, or while an evolution plays. Whether a
    // battle or a script runs isn't known here: GameSession::changeLeader asks.
    [[nodiscard]] engine::Result<void, LeadError> lead(engine::EntityID player, std::size_t index);

    // The Pokemon at `from` waits at `to`; those between move up or down by one.
    // The order is the one in which they come into a fight (D230). False if
    // nobody waits at one of the two, or they are the same.
    [[nodiscard]] bool move(engine::EntityID player, std::size_t from, std::size_t to);

    // The Pokemon at `index` leaves for good. The one that leads can't be released.
    [[nodiscard]] bool release(engine::EntityID player, std::size_t index);

private:
    engine::Registry &registry_;
    ProgressionService &progression_;
    const engine::AssetDatabase &assets_;
    engine::EventBus &events_;
    FormApplyFn applyForm_;
};

} // namespace pokemon_rpg
