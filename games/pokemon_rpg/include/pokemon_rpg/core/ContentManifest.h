#pragma once
#include <array>
#include <filesystem>
#include <string>

#include "pokemon_rpg/core/GameConfig.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// ContentManifest — what assets/game.json says (content/ContentManifestLoader).
// Plain data, so any layer can read it. Owned by PokemonGame, which outlives
// every state. Every other content file is found by its folder (D42).
// ---------------------------------------------------------------------------
// The part of BattleConfig that game.json sets ("battle").
struct BattleTuning
{
    float attackBuffer = BattleConfig{}.attackBuffer;
    float hurtTime = BattleConfig{}.hurtTime;
    float faintBlink = BattleConfig{}.faintBlink;
    float hitFlash = BattleConfig{}.hitFlash;
    int attackers = BattleConfig{}.attackers;
    float circle = BattleConfig{}.circle;
    float reserveCircle = BattleConfig{}.reserveCircle;
    engine::Range<float> rest = BattleConfig{}.rest;
    std::array<int, 4> slotWeights = BattleConfig{}.slotWeights;
    int aimAheadLevel = BattleConfig{}.aimAheadLevel;
    float areaMargin = BattleConfig{}.areaMargin;
    float fade = BattleConfig{}.fade;
    float sendOut = BattleConfig{}.sendOut;
    float ending = BattleConfig{}.ending;
};

struct ContentManifest
{
    static constexpr const char *kFile = "game.json"; // under the asset root

    std::string startScene;       // a scene id; checked by SessionContent::load
    std::string player;           // a prefab id; checked by SessionContent::load
    std::filesystem::path uiFont; // "fonts": {"ui": ...}, resolved under the asset root
    // "healthBar": the look of the battle health bars. Optional, as is each of
    // its keys: what isn't given keeps HealthBarConfig's built-in value.
    // PokemonGame copies it into GameConfig::battle.healthBar.
    HealthBarConfig healthBar;
    // "aimMarker": the look of the marker at the aim during a battle, the same
    // way (copied into GameConfig::battle.aimMarker, D59).
    AimMarkerConfig aimMarker;
    // "experience": {"scale"} (> 0), the pace of levelling (D68), the same way
    // (copied into GameConfig::experience).
    ExperienceConfig experience;
    // "playerHud": the look of the player HUD (E06), the same way (copied into
    // GameConfig::playerHud).
    PlayerHudConfig playerHud;
    // "evolution": the timing of the evolution animation (E08), the same way
    // (copied into GameConfig::evolution).
    EvolutionConfig evolution;
    // "jump": the arc, buffer and recovery of a jump (docs/10_height, D82), the
    // same way (copied into GameConfig::jump).
    JumpConfig jump;
    // "shadow": {"sheet", "frame"}, the frame drawn under every entity with an
    // elevation (D87), copied into GameConfig::shadow. Optional: without it
    // there is no shadow. SessionContent::load checks the sheet has the frame.
    ShadowConfig shadow;
    // "battle": {"attackBuffer", "hurtTime", "faintBlink"} (each > 0), how long a refused
    // attack press is kept (D99), how long a hit stops its target (D101) and the pace at
    // which a beaten one blinks (D176), "hitFlash" (>= 0), how long a hit's white flash is (D190),
    // and {"attackers" (>= 1), "circle", "reserveCircle"} (each > 0),
    // how several opponents share the fight (D129), "rest" ([min, max], 0 < min <= max), how
    // long one rests after its move (D173), "slotWeights" (4, each >= 1), the odds of the
    // moves by slot (D175), "aimAheadLevel" (>= 1), the level
    // from which on one aims ahead (D170), and "areaMargin" (> 0), the
    // size of the battle area (D139), and {"fade" (>= 0), "sendOut" (> 0)}, the times
    // of a battle with a venue (D152), and "ending" (>= 0), how long one goes on after the last faint (D186), the same way (copied into GameConfig::battle).
    BattleTuning battle;
    // "flight": the hover of every flyer (D111), the same way (copied into
    // GameConfig::flight).
    FlightConfig flight;
    // "opponentList": the look of the list of a battle's opponents (D134), the
    // same way (copied into GameConfig::opponentList).
    OpponentListConfig opponentList;
    // "battleArea": the look of the area of a battle (D140), the same way
    // (copied into GameConfig::battle.areaLook).
    BattleAreaConfig battleArea;
    // "teamDrops": {"item", "perLevel" (>= 1), "chance" (> 0, <= 1)}, what a beaten
    // member of a led team leaves (D187), copied into GameConfig::teamDrops. Optional:
    // without it members leave nothing. SessionContent::load checks the item.
    TeamDropConfig teamDrops{};
    // "dropBounce": how a dropped item bounces (D195), the same way as the battle's
    // values (copied into GameConfig::dropBounce).
    DropBounceConfig dropBounce{};
    // "capture": {"item", "range", "speed" (each > 0), "arc", "spin", "flash" (each >= 0)}, the ball
    // the player throws (D213, D227), copied into GameConfig::capture. Optional:
    // without it nothing can be thrown. SessionContent::load checks the item.
    CaptureConfig capture{};
    // "cameraShake": how the picture shakes when the player is hit (D191), the same way
    // (copied into GameConfig::cameraShake).
    CameraShakeConfig cameraShake{};
    // "movement": {"playerSpeed", "npcSpeed", "sprintMultiplier"} (each > 0), the same
    // way (given to registerGameComponents, whose movers are spawned with it).
    MovementConfig movement{};
};

} // namespace pokemon_rpg
