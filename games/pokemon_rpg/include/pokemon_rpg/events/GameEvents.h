#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"

namespace pokemon_rpg
{
struct Species; // content/metadata/Species.h; a handle only needs the name

// ---------------------------------------------------------------------------
// The game's events, published on PokemonGame's EventBus and delivered in
// PokemonGame::OnFrameEnd, every frame, whichever state is on top (D5).
//
// Facts (past tense) report a change that already happened; handlers never
// repeat it (D1). InteractionRequested is a request from interaction
// detection to the interaction runner. Every event has a producer.
// ---------------------------------------------------------------------------

// One interaction the actor could start: `interactionId` about `target`.
// targetKey is the target's InteractableComponent::targetKey (empty = not
// tracked). label is the text of a pick menu, "<name>: <option label>" (empty
// = the interaction id).
struct InteractionCandidate { engine::EntityID target; std::string interactionId; std::string targetKey; std::string label; };

// InteractionSystem: the player pressed interact with interactables in reach,
// or walked into a touch one; InteractionEffect: an item starts a script.
// candidates are in order of preference: nearest entity first, then option
// order (D53). The director runs one, or lets the player pick.
struct InteractionRequested
{
    engine::EntityID actor;
    std::vector<InteractionCandidate> candidates;

    // A request with one candidate.
    static InteractionRequested one(engine::EntityID actor, engine::EntityID target, std::string interactionId,
                                    std::string targetKey = {}, std::string label = {})
    {
        return {actor, {InteractionCandidate{target, std::move(interactionId), std::move(targetKey), std::move(label)}}};
    }
};

// InventoryService::grant: `quantity` of itemId was added to owner's inventory.
struct ItemGranted { engine::EntityID owner; std::string itemId; int quantity; };

// InventoryService::use: one itemId was removed from owner's inventory and applied.
struct ItemUsed { engine::EntityID owner; std::string itemId; };

// GameSession, after a requested map change was applied at the end of tick:
// the registry was cleared and the scene sceneId loaded, so every EntityID from before is
// dead. player and camera are the new ids (the same as GameSession::player()
// and camera()). Subscribers drop any id they kept.
struct MapLoaded { std::string sceneId; engine::EntityID player; engine::EntityID camera; };

// How a battle ended (BattleDirector, D54). Won: the opponent has no HP;
// Lost: the player has none; Fled: the player went beyond the flee distance;
// Aborted: a map load ended it, or a combatant stopped existing.
enum class BattleOutcome : std::uint8_t { Won, Lost, Fled, Aborted };

// BattleDirector::start: a battle between player and opponent began; both are
// combatants now.
struct BattleStarted { engine::EntityID player; engine::EntityID opponent; };

// BattleDirector::resolveHits: `attacker`'s move hit `target` for `amount`
// HP (0 against an immune target), leaving it `hpLeft`. `effectiveness` is
// the type multiplier (×2 super effective, ×0.5 not very, ×0 no effect).
// `move` is the move's display name; `position` is where the target was, as
// a fainted wild target is gone by the time the event is delivered.
struct CombatantDamaged
{
    engine::EntityID attacker;
    engine::EntityID target;
    std::string move;
    int amount = 0;
    int hpLeft = 0;
    float effectiveness = 1.f;
    engine::Vec2f position{0.f, 0.f};
};

// BattleDirector::resolveHits: `entity` has no HP left. The battle's end
// (BattleEnded) follows in the same step.
struct CombatantFainted { engine::EntityID entity; };

// BattleDirector, when a battle ends: its combatant components are removed,
// and on Won a wild opponent was destroyed (so `opponent` may be dead), on
// Lost the player's HP was restored to max. What the opponent was is kept in
// the event, since a defeated wild one is gone by the time it is delivered:
// its species and level (invalid and 0 if it had no CreatureComponent) and
// whether it was wild (ProgressionService awards exp for those, D65).
struct BattleEnded
{
    engine::EntityID player;
    engine::EntityID opponent;
    BattleOutcome outcome;
    engine::AssetHandle<Species> opponentSpecies{};
    int opponentLevel = 0;
    bool opponentWild = false;
};

// ProgressionService::grant: `entity` gained `amount` exp. `position` is where
// it stood, for the popup.
struct ExperienceGained
{
    engine::EntityID entity;
    int amount = 0;
    engine::Vec2f position{0.f, 0.f};
};

// ProgressionService::grant: `entity` reached `level` (one event per level,
// after ExperienceGained), its stats and max HP already raised.
struct LeveledUp
{
    engine::EntityID entity;
    int level = 0;
    engine::Vec2f position{0.f, 0.f};
};

// EvolutionService::commit: `entity` evolved from `from` into `into`; its
// species, stats, max HP and form are already the new ones.
struct Evolved
{
    engine::EntityID entity;
    engine::AssetHandle<Species> from;
    engine::AssetHandle<Species> into;
};

} // namespace pokemon_rpg
