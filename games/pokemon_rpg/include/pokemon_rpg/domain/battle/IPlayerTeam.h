#pragma once

#include <cstddef>
#include <optional>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"

namespace pokemon_rpg
{
struct Species;

// ---------------------------------------------------------------------------
// IPlayerTeam: the port through which BattleDirector has the next of the
// player's team come in when the one that fights faints (wild_pokemon WP12,
// D231), or the one the player asks for (D233). Implemented by PartyService. The player's entity stays the same one and
// changes its Pokemon (D216), so the director's `player` is always who fights.
//
// Within a battle the director calls sendOut or switchTo for each that comes in, recover as
// the battle is decided, then backInOrder as everyone is released. A battle ended by
// a map change calls neither: GameSession does, before the player is carried over.
// ---------------------------------------------------------------------------
class IPlayerTeam
{
public:
    virtual ~IPlayerTeam() = default;

    // Whether one of those who wait has HP left.
    virtual bool canSendOut(engine::EntityID player) const = 0;

    // The player becomes the first of those who wait that has HP left; the one it was
    // waits in that place, as it is. Its species; none, and nothing changes, if nobody can.
    virtual std::optional<engine::AssetHandle<Species>> sendOut(engine::EntityID player) = 0;

    // The player becomes the one at `place` of its team, counted from 0 in the order before
    // the battle (0: who led then); those who joined since come behind. The one it was waits
    // in that one's place. Its species; none, and nothing changes, if nobody is there, it
    // is out already or it has no HP left.
    virtual std::optional<engine::AssetHandle<Species>> switchTo(engine::EntityID player, std::size_t place) = 0;

    // Whether another leads than before the battle, or the places were changed: no backInOrder yet.
    virtual bool isAnotherOut() const = 0;

    // The battle is decided: after a lost one everybody has full HP, else who has
    // none stands up with 1 (D218).
    virtual void recover(engine::EntityID player, bool lost) = 0;

    // Who led before the battle leads again, and the others wait in their places. Those
    // who joined meanwhile stay behind them. Nothing if nobody was sent out.
    virtual void backInOrder(engine::EntityID player) = 0;
};

} // namespace pokemon_rpg
