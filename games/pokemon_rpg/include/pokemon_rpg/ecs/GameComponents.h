#pragma once
#include <optional>
#include <string>
#include <vector>
#include "engine/ecs/ComponentRegistry.h"
#include "engine/math/Range.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/interaction/InteractableComponent.h"
#include "pokemon_rpg/ecs/movement/LocomotionComponent.h"

namespace engine { class Random; }

namespace pokemon_rpg
{
// What a prefab can say about a game entity (docs/04_assets/FORMAT.md §7). Each
// struct is the authored data of one component. The ECS components it adds
// also hold runtime state, which a file can't set.

// "movement": moves freely, driven by input. Adds FreeMovementComponent and
// what moving needs: velocity, direction (down), movement state, an
// ActorIntentComponent (what it is moved by, D94) and a LocomotionComponent
// (on foot unless "locomotion" says otherwise, D109, D110).
struct MovementDef
{
    // Absent: game.json's "movement" (MovementConfig).
    std::optional<float> speed; // world px/s
    std::optional<float> sprintMultiplier;
};

// "locomotion": how a mover starts and what it may become (D110): `mode`
// ("onFoot" or "flying") and `modes` (the kinds it may enter; absent: just
// `mode`; must include it). Needs "movement" or "wander", whose spawn reads it
// into the mover's LocomotionComponent; it adds nothing itself.
struct LocomotionDef
{
    LocomotionKind mode = LocomotionKind::OnFoot;
    LocomotionKinds modes{LocomotionKind::OnFoot};
    bool modeListed = true; // modes includes mode (checked)
};

// "wander": walks around by itself. Adds WanderAIComponent, what moving needs
// (see "movement"), FreeMovementComponent{speed, 1} (its speed, no sprint,
// D97) and, if tiles are given, TileRestrictionComponent. Can't be combined
// with "movement".
struct WanderDef
{
    std::optional<float> speed;      // world px/s; absent: MovementConfig::npcSpeed
    std::vector<engine::Vec2i> allowedTiles; // grid cells; empty = anywhere
};

// "creature": a creature of a species (a species id) at a level rolled in the
// range at every spawn. Adds CreatureComponent, ExperienceComponent (the
// start of that level on the species' curve, Experience::at), StatsComponent
// (from the species' base stats at that level, CreatureStats::at), MovesetComponent
// (from "moves", or else the species' moves, with "slotWeights" if given) and, unless the entity also has
// "health", a full HealthComponent with the max HP of those stats.
struct CreatureDef
{
    std::string species;
    engine::Range<int> level{5, 5};
    std::optional<std::vector<std::string>> moves; // 1–4 move ids replacing the species' moves
    std::optional<std::vector<int>> slotWeights;   // one per move, each >= 1, replacing game.json's (D175)
};

// "wild": marks a wild creature. Adds WildComponent.
struct WildDef
{
};

// "npc": marks a character that isn't a creature, such as the fox that trades (D148). Adds NpcComponent.
struct NpcDef
{
};

// "health": starts full. Adds HealthComponent. On a creature it replaces the
// max HP from its stats.
struct HealthDef
{
    int max = 0;
};

// "healthBar": where the entity's health bar sits in a battle: "offset" image
// px above its position (the top of the head, so frames with empty space
// above the creature don't push the bar up). Needs a "sprite", whose scale
// turns it into world px. Adds HealthBarAnchorComponent.
struct HealthBarDef
{
    float offset = 0.f;
};

// "inventory": starts empty. Adds InventoryComponent.
struct InventoryDef
{
};

// "playerControl": this entity takes the player's input. Adds PlayerControlComponent
// (a marker; the input reaches it through its ActorIntentComponent, D95).
struct PlayerControlDef
{
};

// "interactable": offers interactions (D53). Each option starts one, when the
// player presses the interact key next to the entity's collider ("press", the
// default), walks into it ("touch": once per entry, see TriggerContact), or
// comes within "radius" tiles of it ("proximity": once per entry; the
// collider may be solid).
// Either the shorthand {interaction, trigger} (one option) or {options: [...]},
// each option {interaction, label, trigger, radius}; both may have a "name". Adds
// InteractableComponent. Its targetKey belongs to one placement, so it stays
// empty here. A touch option needs a collider that isn't solid, or the player
// can't walk into it; a press or proximity option needs a collider.
struct InteractableDef
{
    using Trigger = InteractableComponent::Trigger;

    struct Option
    {
        std::string interaction;
        std::string label;
        Trigger trigger = Trigger::Press;
        float radius = 0.f; // tiles, proximity only
    };

    std::string name;
    std::vector<Option> options;
    bool shorthand = true; // read from the shorthand: errors are at "interaction", not "options[0].interaction"
};

// "worldItem": picked up by the player on contact. A collider must not be
// solid, or there is no contact; without one the box is one tile. Adds
// WorldItemComponent.
struct WorldItemDef
{
    std::string item;
    int quantity = 1;
};

// "warp": takes the player to a spawn of another scene when they walk into the
// entity's collider (WarpSystem), which must not be solid. Adds WarpComponent.
// Whether the scene and its spawn exist is checked once every scene is loaded
// (SessionContent::load), not here.
struct WarpDef
{
    std::string scene;
    std::string spawn = "default"; // Scene::kDefaultSpawn, which every scene has
};

// "swarm": a swarm of wanderers of the same scene (docs/12_swarm), on an
// entity of its own whose position is the centre of their territory. Names its
// leader (none: leaderless) and its other members by entity id. Adds
// SwarmComponent without its ids: SceneSpawner fills them in, and gives the
// creatures their SwarmMemberComponent. Whether the ids are wanderers of the
// scene (creatures too, in a swarm with a battle), each in one swarm, and the
// territory lies in the scene is checked with the scene (SceneParser), not here.
struct SwarmDef
{
    std::optional<std::string> leader;
    std::vector<std::string> members; // without the leader
    engine::Vec2f roam{0.f, 0.f};     // tiles to each side of the position
    float spread = 1.f;               // tiles
    float spacing = 0.6f;             // tiles

    struct Battle
    {
        int atOnce = 1; // how many of them fight at a time
    };
    std::optional<Battle> battle; // none: its members fight one by one (D132)
};

// "team": this creature leads a team (docs/14_trainer_battle, D156, D157). It
// fights first, then its members in this order. `field` is the area of its
// scene they fight in. Needs "creature", "interactable" (the script that
// starts the battle) and "movement" (it stands in its place, so it doesn't
// "wander", and walks in the battle), and can't be "wild". Adds TeamComponent
// without its field, which SceneSpawner fills in. Whether the area exists and
// the leader stands beside it is checked with the scene (SceneParser), and
// whether the members have a form once the forms are loaded (SessionContent).
struct TeamDef
{
    struct Member
    {
        std::string species;
        int level = 0; // 1–100
        std::optional<std::vector<std::string>> moves; // 1–4 move ids replacing the species' moves
        std::optional<std::vector<int>> slotWeights;   // as CreatureDef's
    };

    std::string field;
    std::vector<Member> members; // without the leader
};

// Registers the components above. `random` rolls levels at spawn and must
// outlive `components`. Checks look items and interactions up in the asset
// database, so it needs those sections (GameAssets::registerSections).
void registerGameComponents(engine::ComponentRegistry &components, engine::Random &random,
                            const MovementConfig &movement = {});

} // namespace pokemon_rpg
