// Tests for ContentManifestLoader (pokemon_rpg/content/ContentManifestLoader.h), which
// reads game.json. Fixtures: fixtures/content/ (a complete asset root),
// fixtures/broken/manifest/ (wrong type, missing and unknown keys, a path out
// of the root), fixtures/broken/missing_font/, fixtures/health_bar/ and
// fixtures/broken/health_bar/ (the optional "healthBar" look), and
// fixtures/aim_marker/ and fixtures/broken/aim_marker/ (the optional "aimMarker"), fixtures/experience/ and
// fixtures/broken/experience/ (the optional "experience"), fixtures/player_hud/ and fixtures/broken/player_hud/ (the
// optional "playerHud"), fixtures/evolution_timing/ and fixtures/broken/evolution_timing/ (the optional "evolution"),
// fixtures/movement/ and fixtures/broken/movement/ (the optional "movement"),
// fixtures/jump/ and fixtures/broken/jump/ (the optional "jump"), fixtures/shadow/ and fixtures/broken/shadow/ (the
// optional "shadow"), fixtures/battle/ and fixtures/broken/battle/ (the optional "battle"), fixtures/flight/ and
// fixtures/broken/flight/ (the optional "flight"), fixtures/opponent_list/ and fixtures/broken/opponent_list/ (the
// optional "opponentList"), fixtures/battle_area/ and fixtures/broken/battle_area/ (the optional "battleArea"),
// fixtures/team_drops/ and fixtures/broken/team_drops/ (the optional "teamDrops"), fixtures/drop_bounce/ and
// fixtures/broken/drop_bounce/ (the optional "dropBounce"), fixtures/capture/ and fixtures/broken/capture/ (the
// optional "capture").
#include <doctest/doctest.h>

#include <filesystem>
#include <string>

#include "TestAssets.h"
#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/utility/EngineExceptions.h"
#include "pokemon_rpg/content/ContentManifestLoader.h"

namespace pokemon_rpg
{
using engine::AssetLoadException;
using engine::Color;
using engine::FileSystemAssetResolver;

namespace
{
    // The AssetLoadException message loading the manifest under `root` throws, or "".
    std::string loadError(const std::filesystem::path &root)
    {
        try
        {
            (void)ContentManifestLoader::load(FileSystemAssetResolver(root));
        }
        catch (const AssetLoadException &e)
        {
            return e.what();
        }
        return "";
    }
}

TEST_SUITE("ContentManifestLoader")
{
    TEST_CASE("game.json names the start scene, the player and the font, resolved under the asset root")
    {
        const std::filesystem::path root = TestAssets::fixture("content").lexically_normal();
        const ContentManifest manifest = ContentManifestLoader::load(FileSystemAssetResolver(root));

        CHECK(manifest.startScene == "start");
        CHECK(manifest.player == "player");
        CHECK(manifest.uiFont == root / "fonts" / "ui.otf");
    }

    TEST_CASE("a broken manifest lists every problem in one exception")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/manifest").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";

        CHECK(loadError(root) ==
              "ContentManifest: 5 errors:"
              "\n  " + at + "startScene: expected a string, got 1" +
              "\n  " + at + "player: required key is missing" +
              "\n  " + at + "fonts.ui: 'assets://../../content/fonts/ui.otf' leaves the asset root" +
              "\n  " + at + "fonts.title: unknown key" +
              "\n  " + at + "maps: unknown key");
    }

    TEST_CASE("without a healthBar section the bars keep their built-in look")
    {
        const ContentManifest manifest =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content")));
        const HealthBarConfig builtIn;
        CHECK(manifest.healthBar.width == builtIn.width);
        CHECK(manifest.healthBar.height == builtIn.height);
        CHECK(manifest.healthBar.border == builtIn.border);
        CHECK(manifest.healthBar.easeRate == builtIn.easeRate);
        CHECK(manifest.healthBar.high == builtIn.high);
    }

    TEST_CASE("healthBar sets the look of the bars, and a key it leaves out keeps its built-in value")
    {
        const ContentManifest manifest =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("health_bar")));
        const HealthBarConfig &bar = manifest.healthBar;
        const HealthBarConfig builtIn;
        CHECK(bar.width == 80.f);
        CHECK(bar.height == 6.f);
        CHECK(bar.border == 2.f);
        CHECK(bar.margin == 3.f);
        CHECK(bar.easeRate == 0.5f);
        CHECK(bar.highAbove == 0.6f);
        CHECK(bar.midAbove == 0.25f);
        CHECK(bar.borderColor == Color{1, 2, 3, 255}); // alpha 255 when left out
        CHECK(bar.high == Color{10, 20, 30, 40});
        CHECK(bar.background == builtIn.background);
        CHECK(bar.mid == builtIn.mid);
        CHECK(bar.low == builtIn.low);
    }

    TEST_CASE("a broken healthBar lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/health_bar").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";

        CHECK(loadError(root) ==
              "ContentManifest: 9 errors:"
              "\n  " + at + "healthBar.size: width and height must be > 0" +
              "\n  " + at + "healthBar.border: must be >= 0" +
              "\n  " + at + "healthBar.easeRate: must be > 0" +
              "\n  " + at + "healthBar.midAbove: needs 0 <= midAbove <= highAbove <= 1" +
              "\n  " + at + "healthBar.colors.border: expected [r, g, b] or [r, g, b, a]" +
              "\n  " + at + "healthBar.colors.background: each channel must be 0..255" +
              "\n  " + at + "healthBar.colors.high: expected an array, got \"green\"" +
              "\n  " + at + "healthBar.colors.shadow: unknown key" +
              "\n  " + at + "healthBar.width: unknown key");
    }

    TEST_CASE("without an aimMarker section the marker keeps its built-in look")
    {
        const ContentManifest manifest =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content")));
        const AimMarkerConfig builtIn;
        CHECK(manifest.aimMarker.width == builtIn.width);
        CHECK(manifest.aimMarker.height == builtIn.height);
        CHECK(manifest.aimMarker.color == builtIn.color);
    }

    TEST_CASE("aimMarker sets the marker's size, and a key it leaves out keeps its built-in value")
    {
        const ContentManifest manifest =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("aim_marker")));
        CHECK(manifest.aimMarker.width == 12.f);
        CHECK(manifest.aimMarker.height == 6.f);
        CHECK(manifest.aimMarker.color == AimMarkerConfig{}.color);
    }

    TEST_CASE("a broken aimMarker lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/aim_marker").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";

        CHECK(loadError(root) ==
              "ContentManifest: 3 errors:"
              "\n  " + at + "aimMarker.size: width and height must be > 0" +
              "\n  " + at + "aimMarker.color: expected [r, g, b] or [r, g, b, a]" +
              "\n  " + at + "aimMarker.border: unknown key");
    }

    TEST_CASE("without an experience section the pace is 1, and experience.scale sets it")
    {
        CHECK(ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).experience.scale ==
              1.f);
        CHECK(ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("experience"))).experience.scale ==
              2.5f);
    }

    TEST_CASE("a broken experience section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/experience").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 2 errors:"
              "\n  " + at + "experience.scale: must be > 0" +
              "\n  " + at + "experience.level: unknown key");
    }

    TEST_CASE("without a playerHud section the HUD keeps its built-in look")
    {
        const ContentManifest manifest =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content")));
        const PlayerHudConfig builtIn;
        CHECK(manifest.playerHud.marginX == builtIn.marginX);
        CHECK(manifest.playerHud.textSize == builtIn.textSize);
        CHECK(manifest.playerHud.barWidth == builtIn.barWidth);
        CHECK(manifest.playerHud.hpBarWidth == 160.f);
        CHECK(manifest.playerHud.hpBarHeight == 6.f);
        CHECK(manifest.playerHud.fill == builtIn.fill);
    }

    TEST_CASE("playerHud sets the HUD's look, and a key it leaves out keeps its built-in value")
    {
        const ContentManifest manifest =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("player_hud")));
        const PlayerHudConfig &hud = manifest.playerHud;
        const PlayerHudConfig builtIn;
        CHECK(hud.marginX == 20.f);
        CHECK(hud.marginY == 10.f);
        CHECK(hud.textSize == 18u);
        CHECK(hud.hpBarWidth == 110.f);
        CHECK(hud.hpBarHeight == 8.f);
        CHECK(hud.barWidth == 120.f);
        CHECK(hud.barHeight == 3.f);
        CHECK(hud.fill == Color{1, 2, 3, 255});
        CHECK(hud.gap == builtIn.gap);
        CHECK(hud.border == builtIn.border);
        CHECK(hud.text == builtIn.text);
        CHECK(hud.background == builtIn.background);
    }

    TEST_CASE("a broken playerHud lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/player_hud").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 9 errors:"
              "\n  " + at + "playerHud.margin: must be >= 0" +
              "\n  " + at + "playerHud.textSize: must be > 0" +
              "\n  " + at + "playerHud.gap: must be >= 0" +
              "\n  " + at + "playerHud.hpBarSize: width and height must be > 0" +
              "\n  " + at + "playerHud.barSize: width and height must be > 0" +
              "\n  " + at + "playerHud.border: must be >= 0" +
              "\n  " + at + "playerHud.colors.fill: expected [r, g, b] or [r, g, b, a]" +
              "\n  " + at + "playerHud.colors.shadow: unknown key" +
              "\n  " + at + "playerHud.position: unknown key");
    }

    TEST_CASE("opponentList sets the list's look, and what it leaves out keeps its built-in value")
    {
        const OpponentListConfig builtIn;
        const OpponentListConfig none =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).opponentList;
        CHECK(none.textSize == 18u);
        CHECK(none.barWidth == builtIn.barWidth);
        CHECK(none.waitingAlpha == builtIn.waitingAlpha);

        const OpponentListConfig set =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("opponent_list"))).opponentList;
        CHECK(set.marginX == 20.f);
        CHECK(set.marginY == 10.f);
        CHECK(set.textSize == 14u);
        CHECK(set.entryGap == 0.f);
        CHECK(set.barWidth == 120.f);
        CHECK(set.barHeight == 3.f);
        CHECK(set.waitingAlpha == 1.f);
        CHECK(set.gap == builtIn.gap);
    }

    TEST_CASE("a broken opponentList lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/opponent_list").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 7 errors:"
              "\n  " + at + "opponentList.margin: must be >= 0" +
              "\n  " + at + "opponentList.textSize: must be > 0" +
              "\n  " + at + "opponentList.gap: must be >= 0" +
              "\n  " + at + "opponentList.entryGap: must be >= 0" +
              "\n  " + at + "opponentList.barSize: width and height must be > 0" +
              "\n  " + at + "opponentList.waitingAlpha: must be > 0 and <= 1" +
              "\n  " + at + "opponentList.position: unknown key");
    }

    TEST_CASE("battleArea sets the look of the battle area, and what it leaves out keeps its built-in value")
    {
        const BattleAreaConfig builtIn;
        const BattleAreaConfig none =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).battleArea;
        CHECK(none.lineWidth == 3.f);
        CHECK(none.line == builtIn.line);
        CHECK(none.fill.a == 0); // the line alone
        CHECK(none.outside.a == 0);

        const BattleAreaConfig set =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("battle_area"))).battleArea;
        CHECK(set.lineWidth == 5.f);
        CHECK(set.line == builtIn.line);
        CHECK(set.fill == Color{1, 2, 3, 4});
        CHECK(set.outside == Color{5, 6, 7, 8});
    }

    TEST_CASE("a broken battleArea lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/battle_area").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 5 errors:"
              "\n  " + at + "battleArea.lineWidth: must be >= 0" +
              "\n  " + at + "battleArea.colors.line: expected [r, g, b] or [r, g, b, a]" +
              "\n  " + at + "battleArea.colors.outside: each channel must be 0..255" +
              "\n  " + at + "battleArea.colors.inside: unknown key" +
              "\n  " + at + "battleArea.radius: unknown key");
    }

    TEST_CASE("evolution sets the animation's timing, and a key it leaves out keeps its built-in value")
    {
        const EvolutionConfig builtIn;
        const EvolutionConfig none =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).evolution;
        CHECK(none.swaps == builtIn.swaps);
        CHECK(none.fadeIn == builtIn.fadeIn);

        const EvolutionConfig set =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("evolution_timing"))).evolution;
        CHECK(set.fadeIn == 1.f);
        CHECK(set.swaps == 4);
        CHECK(set.hold == 0.f);
        CHECK(set.firstInterval == builtIn.firstInterval);
        CHECK(set.speedUp == builtIn.speedUp);
        CHECK(set.fadeOut == builtIn.fadeOut);
    }

    TEST_CASE("a broken evolution section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/evolution_timing").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 7 errors:"
              "\n  " + at + "evolution.fadeIn: must be >= 0" +
              "\n  " + at + "evolution.swaps: must be >= 1" +
              "\n  " + at + "evolution.firstInterval: must be > 0" +
              "\n  " + at + "evolution.speedUp: must be > 0" +
              "\n  " + at + "evolution.hold: must be >= 0" +
              "\n  " + at + "evolution.fadeOut: must be >= 0" +
              "\n  " + at + "evolution.flashes: unknown key");
    }

    TEST_CASE("cameraShake sets the shake, 0 allowed, and a key it leaves out keeps its built-in value")
    {
        const CameraShakeConfig builtIn;
        const CameraShakeConfig none =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).cameraShake;
        CHECK(none.strength == builtIn.strength);
        CHECK(none.fullAt == builtIn.fullAt);
        CHECK(none.duration == builtIn.duration);

        const CameraShakeConfig set =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("camera_shake"))).cameraShake;
        CHECK(set.strength == engine::Range<float>{0.f, 4.f});
        CHECK(set.fullAt == builtIn.fullAt);
        CHECK(set.duration == 0.f);
    }

    TEST_CASE("a broken cameraShake lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/camera_shake").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 4 errors:"
              "\n  " + at + "cameraShake.strength: min must be >= 0" +
              "\n  " + at + "cameraShake.fullAt: must be > 0 and <= 1" +
              "\n  " + at + "cameraShake.duration: must be >= 0" +
              "\n  " + at + "cameraShake.pace: unknown key");
    }

    TEST_CASE("dropBounce sets the bounce of a drop, 0 allowed, and a key it leaves out keeps its built-in value")
    {
        const auto load = [](const char *fixture)
        { return ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture(fixture))).dropBounce; };
        const DropBounceConfig builtIn;
        const DropBounceConfig none = load("content");
        CHECK(none.height == builtIn.height);
        CHECK(none.airTime == builtIn.airTime);
        CHECK(none.bounces == builtIn.bounces);
        CHECK(none.speedKept == builtIn.speedKept);

        const DropBounceConfig set = load("drop_bounce");
        CHECK(set.height == 0.f);
        CHECK(set.airTime == builtIn.airTime);
        CHECK(set.bounces == 0);
        CHECK(set.speedKept == builtIn.speedKept);
    }

    TEST_CASE("a broken dropBounce lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/drop_bounce").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 5 errors:"
              "\n  " + at + "dropBounce.height: must be >= 0" +
              "\n  " + at + "dropBounce.airTime: must be >= 0" +
              "\n  " + at + "dropBounce.bounces: must be >= 0" +
              "\n  " + at + "dropBounce.speedKept: must be > 0 and <= 1" +
              "\n  " + at + "dropBounce.spin: unknown key");
    }

    TEST_CASE("without a capture section nothing can be thrown, and what one leaves out keeps its built-in value")
    {
        const auto load = [](const char *fixture)
        { return ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture(fixture))).capture; };
        CHECK_FALSE(load("content").enabled());

        const CaptureConfig builtIn;
        const CaptureConfig set = load("capture");
        CHECK(set.item == "ball");
        CHECK(set.range == 3.f);
        CHECK(set.speed == builtIn.speed);
        CHECK(set.arc == 0.f);
        CHECK(set.spin == builtIn.spin);
        CHECK(set.flash == builtIn.flash);
    }

    TEST_CASE("a broken capture section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/capture").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 7 errors:"
              "\n  " + at + "capture.item: must not be empty" +
              "\n  " + at + "capture.range: must be > 0" +
              "\n  " + at + "capture.speed: must be > 0" +
              "\n  " + at + "capture.arc: must be >= 0" +
              "\n  " + at + "capture.spin: must be >= 0" +
              "\n  " + at + "capture.flash: must be >= 0" +
              "\n  " + at + "capture.chance: unknown key");
    }

    TEST_CASE("without a battle section its values are the built-in ones - battle sets them")
    {
        const BattleTuning none = ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).battle;
        CHECK(none.attackBuffer == doctest::Approx(0.25f));
        CHECK(none.hurtTime == doctest::Approx(0.2f));
        CHECK(none.faintBlink == doctest::Approx(0.12f));
        CHECK(none.hitFlash == doctest::Approx(0.08f));
        CHECK(none.attackers == 1);
        CHECK(none.circle == doctest::Approx(1.25f));
        CHECK(none.reserveCircle == doctest::Approx(2.f));
        CHECK(none.rest == engine::Range<float>{1.f, 1.5f});
        CHECK(none.slotWeights == std::array{40, 30, 20, 10});
        CHECK(none.aimAheadLevel == 7);
        CHECK(none.areaMargin == doctest::Approx(0.2f));
        CHECK(none.fade == doctest::Approx(0.3f));
        CHECK(none.sendOut == doctest::Approx(1.f));
        CHECK(none.ending == doctest::Approx(1.5f));
        const BattleTuning set = ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("battle"))).battle;
        CHECK(set.attackBuffer == doctest::Approx(0.4f));
        CHECK(set.hurtTime == doctest::Approx(0.3f));
        CHECK(set.faintBlink == doctest::Approx(0.2f));
        CHECK(set.hitFlash == 0.f); // allowed: no flash
        CHECK(set.attackers == 2);
        CHECK(set.circle == doctest::Approx(1.75f));
        CHECK(set.reserveCircle == doctest::Approx(2.5f));
        CHECK(set.rest == engine::Range<float>{0.5f, 0.75f});
        CHECK(set.slotWeights == std::array{1, 2, 3, 4});
        CHECK(set.aimAheadLevel == 12);
        CHECK(set.areaMargin == doctest::Approx(0.75f));
        CHECK(set.fade == 0.f); // allowed: no fade is seen
        CHECK(set.sendOut == doctest::Approx(1.5f));
        CHECK(set.ending == 0.f); // allowed: only as long as an effect is seen
    }

    TEST_CASE("a broken battle section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/battle").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 15 errors:"
              "\n  " + at + "battle.attackBuffer: must be > 0" +
              "\n  " + at + "battle.hurtTime: must be > 0" +
              "\n  " + at + "battle.faintBlink: must be > 0" +
              "\n  " + at + "battle.hitFlash: must be >= 0" +
              "\n  " + at + "battle.attackers: must be >= 1" +
              "\n  " + at + "battle.circle: must be > 0" +
              "\n  " + at + "battle.reserveCircle: must be > 0" +
              "\n  " + at + "battle.rest: min must be > 0" +
              "\n  " + at + "battle.slotWeights: each must be >= 1" +
              "\n  " + at + "battle.aimAheadLevel: must be >= 1" +
              "\n  " + at + "battle.areaMargin: must be > 0" +
              "\n  " + at + "battle.fade: must be >= 0" +
              "\n  " + at + "battle.sendOut: must be > 0" +
              "\n  " + at + "battle.ending: must be >= 0" +
              "\n  " + at + "battle.fleeDistance: unknown key");
    }

    TEST_CASE("the reserves' circle must be outside the fight's, also against the built-in value")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/battle_circles").lexically_normal();
        CHECK(loadError(root) == "ContentManifest: 1 error:\n  " + (root / "game.json").generic_string() +
                                     ": battle.reserveCircle: must be > circle");
    }

    TEST_CASE("movement sets the speeds and the sprint, and a key it leaves out keeps its built-in value")
    {
        const MovementConfig set =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("movement"))).movement;
        CHECK(set.playerSpeed == 200.f);
        CHECK(set.npcSpeed == MovementConfig{}.npcSpeed);
        CHECK(set.sprintMultiplier == 2.f);
    }

    TEST_CASE("a broken movement section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/movement").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 3 errors:"
              "\n  " + at + "movement.playerSpeed: must be > 0" +
              "\n  " + at + "movement.sprintMultiplier: must be > 0" +
              "\n  " + at + "movement.speed: unknown key");
    }

    TEST_CASE("jump sets the arc, buffer and recovery, and a key it leaves out keeps its built-in value")
    {
        const JumpConfig builtIn;
        const JumpConfig none = ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).jump;
        CHECK(none.height == builtIn.height);
        CHECK(none.airTime == builtIn.airTime);

        const JumpConfig set = ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("jump"))).jump;
        CHECK(set.height == 1.f);
        CHECK(set.airTime == 0.8f);
        CHECK(set.recovery == 0.05f);
        CHECK(set.low == builtIn.low);
        CHECK(set.buffer == builtIn.buffer);
    }

    TEST_CASE("a broken jump section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/jump").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 5 errors:"
              "\n  " + at + "jump.airTime: must be > 0" +
              "\n  " + at + "jump.buffer: must be > 0" +
              "\n  " + at + "jump.recovery: must be > 0" +
              "\n  " + at + "jump.low: must be below height" +
              "\n  " + at + "jump.gravity: unknown key");
    }

    TEST_CASE("flight sets the hover, and a key it leaves out keeps its built-in value (D111)")
    {
        const FlightConfig builtIn; // 0.75, 0.1, 6, 0.04, 1.2
        const FlightConfig none =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).flight;
        CHECK(none.height == builtIn.height);
        CHECK(none.battleHeight == builtIn.battleHeight);
        CHECK(none.ease == builtIn.ease);
        CHECK(none.bob == builtIn.bob);
        CHECK(none.bobPeriod == builtIn.bobPeriod);

        const FlightConfig set = ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("flight"))).flight;
        CHECK(set.height == 1.f);
        CHECK(set.bob == 0.f); // no bob is allowed
        CHECK(set.bobPeriod == 2.f);
        CHECK(set.battleHeight == builtIn.battleHeight);
        CHECK(set.ease == builtIn.ease);
    }

    TEST_CASE("a broken flight section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/flight").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 5 errors:"
              "\n  " + at + "flight.ease: must be > 0" +
              "\n  " + at + "flight.bob: must be >= 0" +
              "\n  " + at + "flight.bobPeriod: must be > 0" +
              "\n  " + at + "flight.battleHeight: must be below height" +
              "\n  " + at + "flight.speed: unknown key");
    }

    TEST_CASE("without a shadow section there is none, and shadow names its sheet and frame")
    {
        const ShadowConfig none =
            ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("content"))).shadow;
        CHECK_FALSE(none.enabled());

        const ShadowConfig set = ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture("shadow"))).shadow;
        CHECK(set.enabled());
        CHECK(set.sheet == "effects/fx"); // what it names is SessionContent's to check
        CHECK(set.frame == "shadow");
    }

    TEST_CASE("a broken shadow section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/shadow").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 3 errors:"
              "\n  " + at + "shadow.sheet: must not be empty" +
              "\n  " + at + "shadow.frame: expected a string, got 3" +
              "\n  " + at + "shadow.size: unknown key");
    }

    TEST_CASE("without a teamDrops section members drop nothing - what it leaves out keeps its built-in value")
    {
        const auto load = [](const char *fixture)
        { return ContentManifestLoader::load(FileSystemAssetResolver(TestAssets::fixture(fixture))).teamDrops; };
        CHECK_FALSE(load("content").enabled());

        const TeamDropConfig set = load("team_drops");
        CHECK(set.enabled());
        CHECK(set.item == "coin"); // whether it exists is SessionContent's to check
        CHECK(set.perLevel == 3);
        CHECK(set.chance == TeamDropConfig{}.chance);
    }

    TEST_CASE("a broken teamDrops section lists every problem")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/team_drops").lexically_normal();
        const std::string at = (root / "game.json").generic_string() + ": ";
        CHECK(loadError(root) ==
              "ContentManifest: 4 errors:"
              "\n  " + at + "teamDrops.item: must not be empty" +
              "\n  " + at + "teamDrops.perLevel: must be >= 1" +
              "\n  " + at + "teamDrops.chance: must be > 0 and <= 1" +
              "\n  " + at + "teamDrops.count: unknown key");
    }

    TEST_CASE("a font that doesn't exist fails the load")
    {
        const std::filesystem::path root = TestAssets::fixture("broken/missing_font").lexically_normal();
        CHECK(loadError(root) == "ContentManifest: 1 error:\n  " + (root / "game.json").generic_string() +
                                     ": fonts.ui: names a missing file: " +
                                     (root / "fonts" / "ui.otf").generic_string());
    }

    TEST_CASE("a missing manifest fails the load")
    {
        const std::string error = loadError(TestAssets::fixture("scripts")); // a folder without game.json
        CHECK(error.starts_with("ContentManifest: "));
    }
}

} // namespace pokemon_rpg
