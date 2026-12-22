#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include "engine/ecs/PrefabLibrary.h"
#include "engine/ecs/SpawnContext.h"
#include "pokemon_rpg/session/SceneLibrary.h"

namespace engine { class AssetDatabase; }
namespace engine { class ComponentRegistry; }
namespace engine { class IMetadataSource; }

namespace pokemon_rpg
{
struct CaptureConfig;
struct ContentManifest;
struct TeamDropConfig;

// ---------------------------------------------------------------------------
// SessionContent — what every GameSession is built from: the prefabs, the
// scenes compiled with them, and the player. Loaded once at startup and
// read-only, so entering a scene reads no file and can't find bad content.
// Owned by PokemonGame, which outlives every session.
// ---------------------------------------------------------------------------
struct SessionContent
{
    engine::PrefabLibrary prefabs;
    SceneLibrary scenes;
    engine::ComponentDefs player; // the prefab game.json names
    // Every species' form (prefabs/forms/<id>, D64) by species id: the look an
    // evolution swaps in. A species without a form prefab isn't listed.
    std::map<std::string, engine::ComponentDefs, std::less<>> forms;
    // The members of every placed team (D157), in the order they are sent out
    // and without the leader, by its target key ("<scene>/<entity id>"). Each is
    // the template kTeamMember with its species, level and moves: what a
    // creature needs but a look, which is its species' form. To make one, spawn
    // it, then apply the form; every member's species has one.
    std::map<std::string, std::vector<engine::ComponentDefs>, std::less<>> teams;

    static constexpr const char *kTeamMember = "creatures/trained_base";

    // Loads prefabs/ and scenes/ under `assetRoot` and resolves what `manifest`
    // names. Throws AssetLoadException listing every problem of one stage:
    // first the prefabs, then the evolution chains (checkEvolutions), the moves'
    // effects (checkMoveEffects) and knockbacks (checkKnockback), what is dropped (checkDrops), what is thrown (checkCapture), then the forms, then the scenes (with their warps and teams) and the manifest (its
    // start scene, player and shadow frame), because a scene can't be checked against a broken
    // prefab. `components` and `assets` (finalized) must outlive the result.
    static SessionContent load(const std::filesystem::path &assetRoot, const ContentManifest &manifest,
                               const engine::IMetadataSource &source, const engine::ComponentRegistry &components,
                               const engine::AssetDatabase &assets);

    // Every set a move's effects name has the clip it is played by (MoveEffects;
    // a travel set needs no "end"), and one that is played once doesn't loop; that the set exists is checked when the assets load. One error per problem.
    static std::vector<std::string> checkMoveEffects(const engine::AssetDatabase &assets,
                                                     const std::filesystem::path &assetRoot);

    // The fastest a hit may push its target (world px/s, D240): 8 px in a fixed step of
    // 1/60 s, the side of the narrowest body. A step isn't swept (engine::Slide), so a
    // faster one could go through something thin.
    static constexpr float kMaxPush = 480.f;

    // No move's knockback pushes faster than kMaxPush in a hurt of `hurtTime` s
    // (battle.hurtTime, which the move's own check can't see). One error per move.
    static std::vector<std::string> checkKnockback(const engine::AssetDatabase &assets, float hurtTime,
                                                   const std::filesystem::path &assetRoot);

    // Everything that can be dropped, by a species or by a team's members
    // (`teamDrops`, whose item must exist too), has its prefab DropService::prefabOf: one
    // that can be placed, a worldItem of that item, in nobody's way. One error per drop.
    static std::vector<std::string> checkDrops(const engine::AssetDatabase &assets, const engine::PrefabLibrary &prefabs,
                                               const TeamDropConfig &teamDrops, const std::filesystem::path &assetRoot);

    // What is thrown (`capture`), if anything, is an item with a prefab as for one that is dropped.
    static std::vector<std::string> checkCapture(const engine::AssetDatabase &assets, const engine::PrefabLibrary &prefabs,
                                                 const CaptureConfig &capture);

    // What a species' own check can't see, because it needs every species and
    // the prefabs: an evolution chain that comes back to where it started, and
    // a species with an evolution, or its "into", that has no form. Each
    // problem reads "<assetRoot>/species/<id>.species.json: evolution...: ...".
    static std::vector<std::string> checkEvolutions(const engine::AssetDatabase &assets, const engine::PrefabLibrary &prefabs,
                                                    const std::filesystem::path &assetRoot);
};

} // namespace pokemon_rpg
