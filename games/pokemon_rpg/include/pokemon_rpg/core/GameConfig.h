#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "engine/math/Range.h"
#include "engine/render/Color.h"

namespace pokemon_rpg
{
// The health bar above a combatant (B07, HealthBarRenderer). game.json's
// "healthBar" sets these; the values here are what it leaves out. Sizes are
// world pixels. The bar is a box `width` x `height` (a full bar: max HP) inside a
// `border` px outline, centred with its outline's bottom `margin` above the
// bar's anchor (the "healthBar" prefab offset, else the top of the sprite's
// frame).
struct HealthBarConfig
{
    float width = 64.f;
    float height = 4.f;
    float border = 1.f;
    float margin = 2.f;
    // How fast the fill moves towards the real HP: bar fractions per second
    // (1 = a full bar drains in a second).
    float easeRate = 1.f;
    // The fill is `high` above highAbove, `mid` above midAbove, `low` at or
    // below it (fractions of a full bar).
    float highAbove = 0.5f;
    float midAbove = 0.2f;
    engine::Color borderColor{16, 16, 16};
    engine::Color background{64, 64, 64, 220};
    engine::Color high{64, 200, 72};
    engine::Color mid{232, 200, 48};
    engine::Color low{216, 56, 48};
};

// The marker at the player's aim (the mouse) while the player is in a battle
// (B10, AimMarkerRenderer). game.json's "aimMarker" sets these; the values
// here are what it leaves out. A `width` x `height` world px rect centred on
// the aim point.
struct AimMarkerConfig
{
    float width = 10.f;
    float height = 10.f;
    engine::Color color{255, 255, 255, 200};
};

// The look of the battle area (group_battle G08, D140, BattleAreaRenderer):
// where it is and how large, BattleDirector::area says. game.json's "battleArea"
// sets these; the values here are what it leaves out. `line` is the colour of
// the area's outline, a line `lineWidth` world px wide along the inside of its edge,
// `fill` of the ground in it and `outside` of everything in view beyond it, over
// the creatures. A colour with alpha 0 isn't drawn.
struct BattleAreaConfig
{
    float lineWidth = 3.f;
    engine::Color line{255, 255, 255, 160};
    engine::Color fill{0, 0, 0, 0};
    engine::Color outside{0, 0, 0, 0};
};

// Battle tuning (D54).
struct BattleConfig
{
    // The player flees when farther than this from every fighting opponent
    // (tiles, position to position).
    float fleeDistance = 6.f;
    // How long an attack press refused for a moment (busy, on cooldown, in
    // the air) is kept and tried again, in seconds (D99). From game.json
    // "battle".
    float attackBuffer = 0.25f;
    // How long a hit stops its target (ActionComponent's Hurt), in seconds
    // (D101). From game.json "battle".
    float hurtTime = 0.2f;
    // How long a beaten opponent is hidden, and then shown, at each blink before it is
    // gone, in seconds (FaintEffect, D176). From game.json "battle".
    float faintBlink = 0.12f;
    // How long whoever is hit is white, fading to their own colours, in seconds
    // (HitFlash, D190); 0: no flash. From game.json "battle".
    float hitFlash = 0.08f;
    // How the opponents share the fight (BattleAISystem, D129, D137, D209), from
    // game.json "battle". `attackers` have the turn at a time. The other fighting
    // ones keep `circle` tiles between their body and the player's, and the reserves
    // `reserveCircle` (more than `circle`) from centre to centre; no fighting one
    // circles farther out than that.
    int attackers = 1;
    float circle = 1.25f;
    float reserveCircle = 2.f;
    // How long an opponent rests after its move, in seconds: a random time between the
    // two (D173). From game.json "battle".
    engine::Range<float> rest{1.f, 1.5f};
    // How often an opponent goes for the move in each slot, against the others it could
    // use then (D175). From game.json "battle"; a creature's own replace them.
    std::array<int, 4> slotWeights{40, 30, 20, 10};
    // The level from which on an opponent aims ahead of a walking player (D170). From
    // game.json "battle".
    int aimAheadLevel = 7;
    // How far the area that goes with the player reaches beyond the reserves'
    // circle (tiles, D139), so that it goes round everyone. From game.json "battle".
    float areaMargin = 0.2f;
    // A battle with a venue (trainer_battle T01, BattlePhase), in seconds: one
    // fade (its Intro and its Outro are two each, out and in; 0: none is seen), and
    // the wait from a faint until the next opponent is in the field; also until the
    // next of the player's team is, in any battle (D231). From game.json "battle".
    float fade = 0.3f;
    float sendOut = 1.f;
    // How long a battle won or lost goes on at least after the last faint, in seconds
    // (its Ending, D186): nobody moves meanwhile. 0: only as long as an effect is seen.
    // From game.json "battle".
    float ending = 1.5f;
    HealthBarConfig healthBar;
    AimMarkerConfig aimMarker;
    BattleAreaConfig areaLook;
};

// Experience tuning (docs/06_exp_evo, D68): a win gives the classic yield times
// `scale` (at least 1 exp). From game.json "experience" (PokemonGame copies
// ContentManifest::experience).
struct ExperienceConfig
{
    float scale = 1.f;
};

// What a beaten member of a led team leaves, but not its leader, which drops what
// its species does (docs/16_battle_state BS07, D187): `perLevel` of `item` for each
// of its levels, with `chance`. game.json's "teamDrops" sets these; SessionContent::load
// checks the item. Left empty, members leave nothing.
struct TeamDropConfig
{
    std::string item;
    int perLevel = 1;
    float chance = 0.5f; // above 0, at most 1 (always)

    bool enabled() const { return !item.empty(); }
};

// How a dropped item jumps up and bounces before it lies still (DropBounce, D195):
// it rises `height` tiles and lands after `airTime` s, then bounces `bounces` times.
// A landing leaves it `speedKept` of its speed, so each arc lasts that share of the
// one before and rises its square. It can be picked up after `airTime`. An `airTime`
// of 0 turns it off. game.json's "dropBounce" sets these; the values here are what it leaves out.
struct DropBounceConfig
{
    float height = 0.4f;
    float airTime = 0.4f;
    int bounces = 2;
    float speedKept = 0.6f; // above 0, at most 1
};

// The ball the player throws (wild_pokemon WP08, CaptureService, ThrownBallSystem): one
// `item` of the inventory a throw. It flies `range` tiles at most, at `speed` tiles/s
// along the ground, in an arc whose top is `arc` times the way above the straight
// line, and turns `spin` times a second. It bounces as a drop does (DropBounceConfig).
// Who is caught is red for `flash` s while it goes into the ball, which waits in the air
// (CatchEffect, D228); 0: gone at once.
// game.json's "capture" sets these; SessionContent::load checks the item. Left
// empty, nothing can be thrown.
struct CaptureConfig
{
    std::string item;
    float range = 4.f; // above 0
    float speed = 7.f; // above 0
    float arc = 0.25f;
    float spin = 2.f;
    float flash = 0.5f;

    bool enabled() const { return !item.empty(); }
};

// The evolution animation (docs/06_exp_evo ARCHITECTURE §5.4, EvolutionTimeline):
// the sprite fades to white over `fadeIn` s, then the form alternates for
// `swaps` intervals, the first `firstInterval` s long and each next one
// `speedUp` times the one before, the last on the new form; it holds white
// for `hold` s and fades back over `fadeOut` s. game.json's "evolution" sets
// these; the values here are what it leaves out.
struct EvolutionConfig
{
    float fadeIn = 0.6f;
    int swaps = 5;
    float firstInterval = 0.45f;
    float speedUp = 0.8f;
    float hold = 0.5f;
    float fadeOut = 0.6f;
};

// The shake of the picture when the player is hit (CameraShake, D191): from
// `strength.min` world px for a scratch to `strength.max` for a hit that takes
// `fullAt` of the player's health or more, dying away over `duration` s. A strength
// or a duration of 0 turns it off. game.json's "cameraShake" sets these; the values
// here are what it leaves out.
struct CameraShakeConfig
{
    engine::Range<float> strength{2.f, 10.f};
    float fullAt = 0.5f; // above 0, at most 1
    float duration = 0.3f;
};

// The player HUD (E06, PlayerHudRenderer): screen space, bottom left, the
// player's Pokemon's name and level on one line ("Squirtle  Lv. 5") with an HP
// bar (D134) and a thin exp bar under it. game.json's "playerHud" sets these;
// the values here are what it leaves out. Sizes are screen pixels. The exp
// bar's outline sits `marginX` from the left edge and `marginY` above the bottom
// edge, the HP bar's `gap` above that, and the text line (`textSize` tall) `gap`
// above the HP bar's. `fill` is the exp bar's; the HP bar's fill has the colours
// of HealthBarConfig.
struct PlayerHudConfig
{
    float marginX = 16.f;
    float marginY = 16.f;
    unsigned int textSize = 22;
    float gap = 4.f;
    float hpBarWidth = 160.f;
    float hpBarHeight = 6.f;
    float barWidth = 160.f; // the exp bar's
    float barHeight = 4.f;
    float border = 1.f;
    engine::Color text{255, 255, 255};
    engine::Color borderColor{16, 16, 16};
    engine::Color background{64, 64, 64, 220};
    engine::Color fill{72, 160, 248};
};

// The list of a battle's opponents (group_battle G07, D134,
// OpponentListRenderer): screen space, bottom right. game.json's "opponentList"
// sets these; the values here are what it leaves out. Sizes are screen pixels.
// The last entry's bar ends `marginX` from the right edge and `marginY` above
// the bottom edge. An entry is a text line (`textSize` tall) `gap` above its HP
// bar's outline; `entryGap` lies between two entries. One that waits to join has
// `waitingAlpha` times the opacity. The outline's width and the colours are the
// player HUD's, the fills' the health bars'.
struct OpponentListConfig
{
    float marginX = 16.f;
    float marginY = 16.f;
    unsigned int textSize = 18;
    float gap = 3.f;
    float entryGap = 8.f;
    float barWidth = 180.f;
    float barHeight = 4.f;
    float waitingAlpha = 0.45f;
};

// How fast movers walk. game.json's "movement" sets these; the values here are
// what it leaves out. Speeds are world px/s: `playerSpeed` for the entity with
// "playerControl", `npcSpeed` for every other mover. A prefab's or placement's
// own "speed" or "sprintMultiplier" replaces them (GameComponents.h).
struct MovementConfig
{
    float playerSpeed = 128.f;
    float npcSpeed = 60.f;
    float sprintMultiplier = 1.5f; // > 0; times the speed while sprinting
};

// The jump (docs/10_height, D82, D84): one arc for every form. game.json's "jump"
// sets these; the values here are what it leaves out. Heights are tiles, times
// seconds. A jump rises `height` and lands `airTime` after its take-off. `low`
// is the highest top a walker is meant to be stopped by and a jumper to clear
// (content is checked against it, H06). A press that can't take off is kept:
// one in the air for `buffer` s, and once grounded it waits out the
// `recovery` that follows every landing.
struct JumpConfig
{
    float height = 0.5f;
    float airTime = 0.55f;
    float low = 0.25f;
    float buffer = 0.1f;
    float recovery = 0.15f;
};

// The hover of a flyer (docs/11_actor_state, D111, D114): one for every flyer.
// game.json's "flight" sets these; the values here are what it leaves out.
// Heights are tiles above the floor, times seconds. Out of a battle a flyer
// hovers at `height`, in one at `battleHeight` (within a dash's reach); its
// height eases to the goal at `ease` per second (1 − e^(−ease·dt) of the way a
// step) and bobs `bob` up and down every `bobPeriod` s.
struct FlightConfig
{
    float height = 0.75f;
    float battleHeight = 0.1f;
    float ease = 6.f;
    float bob = 0.04f;
    float bobPeriod = 1.2f;
};

// The shadow under every entity with an elevation (docs/10_height, D87): a frame
// of a sheet, named by game.json's "shadow" ({"sheet", "frame"}, checked
// against the sheets by SessionContent::load). Left empty, no shadow is drawn.
struct ShadowConfig
{
    std::string sheet;
    std::string frame;

    bool enabled() const { return !sheet.empty(); }
};

// ---------------------------------------------------------------------------
// GameConfig — the single source of the game's tuning values: tile size,
// resolution, the random seed and the battle's tuning. Speeds and health
// are in the prefabs; the look of the health bars, the aim marker and the battle area is in
// game.json (PokemonGame copies ContentManifest::healthBar, ::aimMarker and ::battleArea
// into battle, D58, D59, D140), and so are the player HUD's (::playerHud), the opponents' list's (::opponentList), the evolution animation's (::evolution), the shake's (::cameraShake)
// and the jump's (::jump), the shadow's (::shadow), the flight's (::flight) and what a team's members drop (::teamDrops) and how a drop bounces (::dropBounce) and the ball one throws (::capture). Built once by PokemonGame, which
// derives EngineConfig from it, and handed to everything else as
// `const GameConfig&` (GameContext::config) or as explicit arguments to
// free-function systems.
//
// D2: the window is a real 16:9 (1024x576). The visible tile counts are
// derived from the resolution as floats, so the view is 8 x 4.5 tiles.
// ---------------------------------------------------------------------------
struct GameConfig
{
    std::string windowTitle = "Pokemon Game";
    unsigned int resolutionWidth = 1024;
    unsigned int resolutionHeight = 576; // 1024 * 9 / 16
    unsigned int frameRateLimit = 60;    // 0 = uncapped

    float tileSize = 128.f; // world pixels per tile

    // Seeds the game's Random. Fixed by default, so every run makes the same
    // random choices (as the unseeded C rand() did before S05). See D15.
    std::uint32_t seed = 1;

    BattleConfig battle;
    ExperienceConfig experience;
    TeamDropConfig teamDrops;
    DropBounceConfig dropBounce;
    CaptureConfig capture;
    PlayerHudConfig playerHud;
    OpponentListConfig opponentList;
    EvolutionConfig evolution;
    CameraShakeConfig cameraShake;
    JumpConfig jump;
    ShadowConfig shadow;
    FlightConfig flight;

    float visibleTilesX() const { return static_cast<float>(resolutionWidth) / tileSize; }
    float visibleTilesY() const { return static_cast<float>(resolutionHeight) / tileSize; }

    // World-space size of the gameplay camera: the visible tiles at 1 world
    // pixel per screen pixel, so the camera has the window's aspect ratio.
    float cameraViewWidth() const { return visibleTilesX() * tileSize; }
    float cameraViewHeight() const { return visibleTilesY() * tileSize; }
};

} // namespace pokemon_rpg
