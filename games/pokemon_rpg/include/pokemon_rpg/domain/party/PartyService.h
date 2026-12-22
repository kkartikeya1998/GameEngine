#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/utility/Result.h"
#include "pokemon_rpg/domain/battle/IPlayerTeam.h"
#include "pokemon_rpg/domain/progression/EvolutionService.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"

namespace engine { class AssetDatabase; }
namespace engine { class EventBus; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class HealthService;
class ProgressionService;

// Why another can't lead now (PartyService::lead, GameSession::changeLeader).
enum class LeadError : std::uint8_t
{
    NobodyThere, // no one waits at that index, or the player is no creature
    Evolving,    // an evolution plays
    UsingMove,   // the leader uses a move
    Hurt,        // it was just hit
    Airborne,    // it is in a jump
    InBattle,    // a battle runs (GameSession knows; here, only once another was sent out)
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
// In a battle it is the director's IPlayerTeam: who faints changes places with the
// next one, or the player switches (D233), and after the battle the places are changed back (D218, D231). Until
// then nobody can be made the leader, moved or released.
//
// Owned by GameSession, after progression_. Registry is the session's World's,
// HealthService and ProgressionService the session's, all declared before it; the
// AssetDatabase and EventBus are PokemonGame's and outlive every session.
// applyForm is bound by GameSession to its own content.
// ---------------------------------------------------------------------------
class PartyService final : public IPlayerTeam
{
public:
    static constexpr std::size_t kMaxSize = 6; // with the one that leads (D215)

    PartyService(engine::Registry &registry, HealthService &health, ProgressionService &progression, const engine::AssetDatabase &assets,
                 engine::EventBus &events, FormApplyFn applyForm);

    // Those who wait. Valid until the team changes, or a PartyComponent is added or removed.
    std::span<const CreatureRecord> others(engine::EntityID player) const;
    // The one that leads, as it is now; nothing if `player` is no creature.
    std::optional<CreatureRecord> leader(engine::EntityID player) const { return CreatureRecord::of(registry_, player); }
    // With the one that leads.
    std::size_t size(engine::EntityID player) const { return others(player).size() + 1; }
    bool isFull(engine::EntityID player) const { return size(player) >= kMaxSize; }
    // How many have HP left, with the one that leads.
    std::size_t ableToFight(engine::EntityID player) const;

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

    // IPlayerTeam. sendOut asks nothing of what the one that fainted does: the
    // director has stopped it. A level gained by who was sent out stays with it, and
    // it evolves once it leads outside a battle.
    bool canSendOut(engine::EntityID player) const override;
    std::optional<engine::AssetHandle<Species>> sendOut(engine::EntityID player) override;
    // As sendOut; the director has asked whether the one that is out may go.
    std::optional<engine::AssetHandle<Species>> switchTo(engine::EntityID player, std::size_t place) override;
    bool isAnotherOut() const override { return !sentOut_.empty(); }
    void recover(engine::EntityID player, bool lost) override;
    void backInOrder(engine::EntityID player) override;

private:
    // The player becomes the Pokemon at `index`, and the one it was waits there; all that
    // `lead` says of it. False, and nothing changes, if there is none or the player is no creature.
    bool changePlaces(engine::EntityID player, std::size_t index);
    // changePlaces within a battle, noted in sentOut_. The species that is out now; none if it failed.
    std::optional<engine::AssetHandle<Species>> bringOut(engine::EntityID player, std::size_t index);
    // The player, until now `before`, becomes `next`: the five components, the look, the
    // evolution's check, and PartyChanged. The records are the caller's to change.
    void become(engine::EntityID player, const CreatureRecord &next, const CreatureRecord &before);
    // The place of the first who waits with HP left.
    std::optional<std::size_t> nextAble(engine::EntityID player) const;
    // Where the one waits now that was at `place` of the team before the battle (0: who led);
    // none if nobody was, or it is out.
    std::optional<std::size_t> indexOfPlace(engine::EntityID player, std::size_t place) const;

    engine::Registry &registry_;
    HealthService &health_;
    ProgressionService &progression_;
    const engine::AssetDatabase &assets_;
    engine::EventBus &events_;
    FormApplyFn applyForm_;
    // The places changed in the running battle, in order: changing them back from the last
    // to the first restores the team. A change that undoes the last one removes it. Whoever joins meanwhile comes behind them.
    std::vector<std::size_t> sentOut_;
};

} // namespace pokemon_rpg
