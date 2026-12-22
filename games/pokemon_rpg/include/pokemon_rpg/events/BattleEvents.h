#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct MoveMetadata; // content/metadata/MoveMetadata.h; a handle only needs the name
struct Species;      // content/metadata/Species.h

/// @file
/// Battle events: how a battle starts, its hits and how it ends
/// (BattleDirector). Published on PokemonGame's EventBus and delivered in
/// PokemonGame::onFrameEnd, every frame, whichever state is on top (D5). Facts
/// (past tense) report a change that already happened; handlers never repeat it
/// (D1). Every event has a producer.

/// How a battle ended (BattleDirector, D54, D130). Won: no opponent is left,
/// the last one had no HP; Lost: the player has none, and an opponent is left;
/// Fled: the player went beyond the flee distance of every fighting opponent;
/// Caught: no opponent is left, and the last one went into a ball (D229);
/// Aborted: a map load ended it, or the player or the last opponent stopped
/// existing.
enum class BattleOutcome : std::uint8_t { Won, Lost, Fled, Caught, Aborted };

/// BattleDirector::start: a battle between `player` and `opponents` began.
/// They are in the order they join: the first ones fight already, the others
/// wait in reserve.
struct BattleStarted
{
    engine::EntityID player;
    std::vector<engine::EntityID> opponents;
};

/// BattleDirector::resolveHits: `attacker`'s move hit `target` for `amount`
/// HP, at least 1, leaving it `hpLeft` of `hpMax`. `hpLost` is
/// what it really lost: `amount`, but not more than it had. `effectiveness` is
/// the type multiplier (×2 super effective, ×0.5 not very); at ×0 it is a MoveHadNoEffect.
/// `move` is the move's display name and `used` the move itself. `position` is
/// where the target was and `middle` the middle of its body as drawn (bodyMiddle),
/// as a fainted wild target is gone by the time the event is delivered. `head` is how
/// far above `position` its head was drawn, in px (drawnHeadHeight): its bar is over it.
struct CombatantDamaged
{
    engine::EntityID attacker;
    engine::EntityID target;
    std::string move;
    int amount = 0;
    int hpLeft = 0;
    int hpLost = 0;
    int hpMax = 0;
    float effectiveness = 1.f;
    engine::Vec2f position{0.f, 0.f};
    engine::AssetHandle<MoveMetadata> used{};
    engine::Vec2f middle{0.f, 0.f};
    float head = 0.f;
};

/// Why a move does nothing to one it reaches (D193). Type: its type is immune to
/// the move's (×0). Flying: it flies, and the move lies on the ground (groundOnly).
enum class NoEffectReason : std::uint8_t { Type, Flying };

/// BattleDirector::resolveHits: `attacker`'s move `used` reached `target` and did
/// nothing to it: no HP lost, not hurt, its own move goes on. In place of
/// CombatantDamaged, never with it. One who dodged the move (a jump, a rock) isn't
/// reported. `position` and `head` as CombatantDamaged's.
struct MoveHadNoEffect
{
    engine::EntityID attacker;
    engine::EntityID target;
    engine::AssetHandle<MoveMetadata> used{};
    NoEffectReason reason = NoEffectReason::Type;
    engine::Vec2f position{0.f, 0.f};
    float head = 0.f;
};

/// BattleDirector::resolveHits: a hit left `entity` with no HP. For an
/// opponent OpponentDefeated follows. For the last opponent, and for the player if nobody of
/// its team can fight on, the battle's end is decided in the same step; else a
/// PlayerSentOut follows.
struct CombatantFainted { engine::EntityID entity; };

/// BattleDirector: `player` beat `opponent`, which has no HP left, by a hit or
/// by other code (D131). Once per opponent, before any BattleEnded it leads to.
/// What the opponent was is kept in the event, since a wild one is destroyed
/// by the time it is delivered: its species and level, whether it was wild, and
/// whether it fought in a led team, its leader too (D156), and whether it is that
/// leader. `position` is where it stood, a dash taken back; nothing if it was in no place
/// (a member beaten before it was sent out). ProgressionService awards exp for both
/// kinds (D65, D153), DropService leaves what they drop (D187).
struct OpponentDefeated
{
    engine::EntityID player;
    engine::EntityID opponent;
    engine::AssetHandle<Species> species{};
    int level = 0;
    bool wild = false;
    bool team = false;
    bool leader = false;
    std::optional<engine::Vec2f> position{};
};

/// BattleDirector: the next of a side that sends its Pokemon out one after the
/// other is in the field (trainer_battle T06b, D157): `opponent`, of `species`, fights
/// `player` from now on. Once for each, in a battle with a venue only, and not
/// for those who fight from the start: in the open world a reserve joins without it.
struct OpponentSentOut
{
    engine::EntityID player;
    engine::EntityID opponent;
    engine::AssetHandle<Species> species{};
};

/// BattleDirector: the next of `player`'s team is in the field in place of the one that
/// fainted (wild_pokemon WP12, D231), or the one the player switched to (D233). `player` is the same entity as before and is of `species`
/// now. In any battle, with a venue or not.
struct PlayerSentOut
{
    engine::EntityID player;
    engine::AssetHandle<Species> species{};
};

/// BattleDirector, when `player`'s battle ends: its combatant components are
/// removed, and on Lost the player's HP was restored to max (its whole team's). Who led before leads again. Whom the player
/// beat was said by OpponentDefeated.
struct BattleEnded
{
    engine::EntityID player;
    BattleOutcome outcome;
};

} // namespace pokemon_rpg
