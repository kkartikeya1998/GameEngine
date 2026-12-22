#include "pokemon_rpg/session/SessionContent.h"
#include <format>
#include <string>
#include <utility>
#include <vector>
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"
#include "external/json.hpp"
#include "engine/assets/AssetDatabase.h"
#include "engine/assets/metadata/AnimationSet.h"
#include "engine/assets/metadata/Sheet.h"
#include "engine/ecs/EngineComponents.h"
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/domain/items/DropService.h"
#include "pokemon_rpg/ecs/GameComponents.h"

namespace pokemon_rpg
{
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::AssetLoadException;
using engine::ColliderDef;
using engine::ComponentDefs;
using engine::ComponentRegistry;
using engine::IMetadataSource;
using engine::PrefabLibrary;
using engine::Sheet;

namespace
{
    [[noreturn]] void fail(const char *stage, const std::vector<std::string> &errors)
    {
        std::string message =
            std::format("{}: {} content error{}:", stage, errors.size(), errors.size() == 1 ? "" : "s");
        for (const std::string &error : errors)
            message += "\n  " + error;
        throw AssetLoadException(message);
    }

    // A warp's target can only be checked once every scene is loaded, so the
    // warp component's own check can't do it. Only placed warps are checked:
    // a prefab that isn't placed can't take anyone anywhere.
    void checkWarps(const SceneLibrary &scenes, const std::filesystem::path &folder, std::vector<std::string> &errors)
    {
        scenes.forEach([&](const Scene &scene)
        {
            const std::string file = (folder / (scene.id + ".scene.json")).generic_string();
            for (std::size_t i = 0; i < scene.entities.size(); ++i)
            {
                const WarpDef *warp = scene.entities[i].components.find<WarpDef>();
                if (!warp)
                    continue;
                const std::string at = std::format("{}: entities[{}].components.warp", file, i);
                const Scene *target = scenes.find(warp->scene);
                if (!target)
                    errors.push_back(std::format("{}.scene: unknown scene '{}'", at, warp->scene));
                else if (!target->spawns.contains(warp->spawn))
                    errors.push_back(
                        std::format("{}.spawn: scene '{}' has no spawn '{}'", at, warp->scene, warp->spawn));
            }
        });
    }

    // What keeps `item` from lying on the ground as a drop, or "".
    std::string dropProblem(const PrefabLibrary &prefabs, const std::string &item)
    {
        const std::string prefab = DropService::prefabOf(item);
        if (!prefabs.contains(prefab))
            return std::format("'{}' has no prefab prefabs/{} to lie on the ground", item, prefab);
        const auto defs = prefabs.compile(prefab, nlohmann::json::object(), prefab);
        if (!defs.ok()) // a template
            return std::format("prefabs/{} can't be dropped: {}", prefab, defs.error().front());
        const WorldItemDef *worldItem = defs.value().find<WorldItemDef>();
        if (!worldItem || worldItem->item != item)
            return std::format("prefabs/{} needs a worldItem of '{}'", prefab, item);
        const ColliderDef *collider = defs.value().find<ColliderDef>();
        if (!collider || collider->solid)
            return std::format("prefabs/{} needs a collider with \"solid\": false", prefab);
        return "";
    }

    // The same for an `item` that game.json names, which may not even exist.
    std::string groundItemProblem(const AssetDatabase &assets, const PrefabLibrary &prefabs, const std::string &item)
    {
        return assets.find<ItemMetadata>(item) ? dropProblem(prefabs, item) : std::format("unknown item '{}'", item);
    }

    using Forms = std::map<std::string, ComponentDefs, std::less<>>;
    using Teams = std::map<std::string, std::vector<ComponentDefs>, std::less<>>;

    // SessionContent::teams. The component's check has seen the species, levels
    // and moves; a form, and the template, are what it can't see.
    Teams compileTeams(const SceneLibrary &scenes, const PrefabLibrary &prefabs, const Forms &forms,
                       const std::filesystem::path &folder, std::vector<std::string> &errors)
    {
        Teams teams;
        scenes.forEach([&](const Scene &scene)
        {
            const std::string file = (folder / (scene.id + ".scene.json")).generic_string();
            for (std::size_t i = 0; i < scene.entities.size(); ++i)
            {
                const TeamDef *team = scene.entities[i].components.find<TeamDef>();
                if (!team)
                    continue;
                std::vector<ComponentDefs> &members = teams[scene.id + "/" + scene.entities[i].id];
                for (std::size_t m = 0; m < team->members.size(); ++m)
                {
                    const TeamDef::Member &member = team->members[m];
                    const std::string at = std::format("{}: entities[{}].components.team.members[{}]", file, i, m);
                    if (!forms.contains(member.species))
                        errors.push_back(std::format("{}.species: '{}' has no form prefabs/forms/{} "
                                                     "(run games/pokemon_rpg/scripts/import_pokemon.py)",
                                                     at, member.species, member.species));
                    nlohmann::json overrides = nlohmann::json::object();
                    nlohmann::json &creature = overrides["creature"];
                    creature["species"] = member.species;
                    creature["level"] = std::vector<int>{member.level, member.level};
                    if (member.moves)
                        creature["moves"] = *member.moves;
                    if (member.slotWeights)
                        creature["slotWeights"] = *member.slotWeights;
                    auto defs = prefabs.compile(SessionContent::kTeamMember, overrides, at);
                    if (defs.ok())
                        members.push_back(std::move(defs).value());
                    else
                        errors.insert(errors.end(), defs.error().begin(), defs.error().end());
                }
            }
        });
        return teams;
    }
}

std::vector<std::string> SessionContent::checkEvolutions(const AssetDatabase &assets, const PrefabLibrary &prefabs,
                                                         const std::filesystem::path &assetRoot)
{
    std::vector<std::string> errors;
    const auto &species = assets.repository<Species>();
    species.forEach([&](const std::string &id, const Species &entry)
    {
        if (!entry.evolution)
            return;
        const std::string file = (assetRoot / "species" / (id + ".species.json")).generic_string();
        const std::string &into = entry.evolution->into;

        // Each species has at most one "into", so a chain longer than the
        // number of species has come back on itself.
        std::string chain = id;
        const Species *next = species.find(into);
        std::string nextId = into;
        for (std::size_t steps = 0; next && steps <= species.size(); ++steps)
        {
            chain += " -> " + nextId;
            if (nextId == id)
            {
                errors.push_back(std::format("{}: evolution.into: the chain {} comes back to '{}'", file, chain, id));
                break;
            }
            if (!next->evolution)
                break;
            nextId = next->evolution->into;
            next = species.find(nextId);
        }

        if (!prefabs.contains("forms/" + id))
            errors.push_back(std::format("{}: evolution: '{}' has no form prefabs/forms/{} to evolve from "
                                         "(run games/pokemon_rpg/scripts/import_pokemon.py)",
                                         file, id, id));
        if (species.find(into) && !prefabs.contains("forms/" + into))
            errors.push_back(std::format("{}: evolution.into: '{}' has no form prefabs/forms/{} to evolve into "
                                         "(run games/pokemon_rpg/scripts/import_pokemon.py)",
                                         file, into, into));
    });
    return errors;
}

std::vector<std::string> SessionContent::checkMoveEffects(const AssetDatabase &assets,
                                                          const std::filesystem::path &assetRoot)
{
    std::vector<std::string> errors;
    assets.repository<MoveMetadata>().forEach([&](const std::string &id, const MoveMetadata &move)
    {
        const std::string file = (assetRoot / "moves" / (id + ".move.json")).generic_string();
        const auto check = [&](const char *key, const std::string &setId, const char *clip, bool required, bool once)
        {
            const AnimationSet *set = setId.empty() ? nullptr : assets.find<AnimationSet>(setId);
            if (!set)
                return;
            const auto found = set->clips.find(clip);
            if (found == set->clips.end())
            {
                if (required)
                    errors.push_back(std::format("{}: effects.{}: '{}' has no clip '{}'", file, key, setId, clip));
            }
            else if (once && found->second.loop)
                errors.push_back(std::format("{}: effects.{}: the clip '{}' of '{}' is played once and must not loop",
                                             file, key, clip, setId));
        };
        check("cast", move.effects.cast, MoveEffects::kCastClip, true, true);
        check("travel", move.effects.travel, MoveEffects::kTravelClip, true, false);
        check("travel", move.effects.travel, MoveEffects::kEndClip, false, true);
        check("hit", move.effects.hit, MoveEffects::kHitClip, true, true);
        check("impact", move.effects.impact, MoveEffects::kImpactClip, true, true);
        check("burst", move.effects.burst, MoveEffects::kBurstClip, true, true);
    });
    return errors;
}

std::vector<std::string> SessionContent::checkKnockback(const AssetDatabase &assets, float hurtTime,
                                                        const std::filesystem::path &assetRoot)
{
    std::vector<std::string> errors;
    const float most = kMaxPush * hurtTime / static_cast<float>(assets.tileSize()); // tiles
    assets.repository<MoveMetadata>().forEach([&](const std::string &id, const MoveMetadata &move)
    {
        if (move.knockback > most)
            errors.push_back(std::format("{}: knockback: must be at most {:.3g} tiles with a battle.hurtTime of {:g} s (got {:g})",
                                         (assetRoot / "moves" / (id + ".move.json")).generic_string(), most, hurtTime,
                                         move.knockback));
    });
    return errors;
}

std::vector<std::string> SessionContent::checkDrops(const AssetDatabase &assets, const PrefabLibrary &prefabs,
                                                    const TeamDropConfig &teamDrops,
                                                    const std::filesystem::path &assetRoot)
{
    std::vector<std::string> errors;
    assets.repository<Species>().forEach([&](const std::string &id, const Species &species)
    {
        const std::string file = (assetRoot / "species" / (id + ".species.json")).generic_string();
        for (std::size_t i = 0; i < species.drops.size(); ++i)
            if (const std::string problem = dropProblem(prefabs, species.drops[i].item); !problem.empty())
                errors.push_back(std::format("{}: drops[{}].item: {}", file, i, problem));
    });
    if (teamDrops.enabled())
    {
        const std::string problem = groundItemProblem(assets, prefabs, teamDrops.item);
        if (!problem.empty())
            errors.push_back(std::format("{}: teamDrops.item: {}", ContentManifest::kFile, problem));
    }
    return errors;
}

std::vector<std::string> SessionContent::checkCapture(const AssetDatabase &assets, const PrefabLibrary &prefabs,
                                                      const CaptureConfig &capture)
{
    if (!capture.enabled())
        return {};
    const std::string problem = groundItemProblem(assets, prefabs, capture.item);
    if (problem.empty())
        return {};
    return {std::format("{}: capture.item: {}", ContentManifest::kFile, problem)};
}

SessionContent SessionContent::load(const std::filesystem::path &assetRoot, const ContentManifest &manifest,
                                    const IMetadataSource &source, const ComponentRegistry &components,
                                    const AssetDatabase &assets)
{
    auto prefabs = PrefabLibrary::load(assetRoot / "prefabs", source, components, assets);
    if (!prefabs.ok())
        fail("Prefabs", prefabs.error());

    std::vector<std::string> errors = checkEvolutions(assets, prefabs.value(), assetRoot);
    if (!errors.empty())
        fail("Evolutions", errors);
    errors = checkMoveEffects(assets, assetRoot);
    if (!errors.empty())
        fail("Move effects", errors);
    errors = checkKnockback(assets, manifest.battle.hurtTime, assetRoot);
    if (!errors.empty())
        fail("Knockback", errors);
    errors = checkDrops(assets, prefabs.value(), manifest.teamDrops, assetRoot);
    if (!errors.empty())
        fail("Drops", errors);
    errors = checkCapture(assets, prefabs.value(), manifest.capture);
    if (!errors.empty())
        fail("Capture", errors);

    Forms forms;
    assets.repository<Species>().forEach([&](const std::string &id, const Species &)
    {
        const std::string form = "forms/" + id;
        if (!prefabs.value().contains(form))
            return;
        auto defs = prefabs.value().compile(form, nlohmann::json::object(), form);
        if (defs.ok())
            forms.emplace(id, std::move(defs).value());
        else
            errors.insert(errors.end(), defs.error().begin(), defs.error().end());
    });
    if (!errors.empty())
        fail("Forms", errors);

    Teams teams;
    auto scenes = SceneLibrary::load(assetRoot / "scenes", source, prefabs.value(), assets);
    if (!scenes.ok())
        errors = scenes.error(); // a start scene or warp target that isn't found may be one of these
    else
    {
        checkWarps(scenes.value(), assetRoot / "scenes", errors);
        teams = compileTeams(scenes.value(), prefabs.value(), forms, assetRoot / "scenes", errors);
        if (!scenes.value().find(manifest.startScene))
            errors.push_back(
                std::format("{}: startScene: unknown scene '{}'", ContentManifest::kFile, manifest.startScene));
    }

    // compile() and not a lookup, so that a template is reported too.
    auto player = prefabs.value().compile(manifest.player, nlohmann::json::object(), "player");
    if (!player.ok())
        for (const std::string &error : player.error())
            errors.push_back(std::format("{}: {}", ContentManifest::kFile, error));
    if (manifest.shadow.enabled()) // the frame every entity with an elevation stands on (D87)
    {
        if (const Sheet *sheet = assets.find<Sheet>(manifest.shadow.sheet); !sheet)
            errors.push_back(std::format("{}: shadow.sheet: unknown sheet '{}'", ContentManifest::kFile,
                                         manifest.shadow.sheet));
        else if (!sheet->frames.contains(manifest.shadow.frame))
            errors.push_back(std::format("{}: shadow.frame: sheet '{}' has no frame '{}'", ContentManifest::kFile,
                                         manifest.shadow.sheet, manifest.shadow.frame));
    }
    if (!errors.empty())
        fail("Scenes", errors);

    LOG_INFO(std::format("SessionContent: {} prefabs, {} scenes, {} forms", prefabs.value().size(), scenes.value().size(),
                         forms.size()));
    return SessionContent{std::move(prefabs).value(), std::move(scenes).value(), std::move(player).value(),
                          std::move(forms), std::move(teams)};
}

} // namespace pokemon_rpg
