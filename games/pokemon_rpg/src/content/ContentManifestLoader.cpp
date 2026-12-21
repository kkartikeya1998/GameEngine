#include "pokemon_rpg/content/ContentManifestLoader.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "engine/assets/IAssetResolver.h"
#include "engine/assets/JsonReader.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"

namespace pokemon_rpg
{
using engine::AssetError;
using engine::AssetLoadException;
using engine::Color;
using engine::IAssetResolver;
using engine::JsonMetadataSource;
using engine::JsonReader;
using engine::Result;
using engine::Vec2f;

namespace
{
    // [r, g, b] or [r, g, b, a], each 0..255; `fallback` if the key is absent.
    Color readColor(JsonReader &in, std::string_view key, Color fallback, const std::vector<std::string> &errors)
    {
        if (!in.contains(key))
            return fallback;
        const std::size_t before = errors.size();
        const std::vector<int> c = in.optional<std::vector<int>>(key, {});
        if (errors.size() != before) // not an array of integers: already reported
            return fallback;
        if (c.size() != 3 && c.size() != 4)
        {
            in.error(key, "expected [r, g, b] or [r, g, b, a]");
            return fallback;
        }
        for (int channel : c)
            if (channel < 0 || channel > 255)
            {
                in.error(key, "each channel must be 0..255");
                return fallback;
            }
        const auto at = [&](std::size_t i) { return static_cast<std::uint8_t>(c[i]); };
        return Color{at(0), at(1), at(2), c.size() == 4 ? at(3) : std::uint8_t{255}};
    }

    void readHealthBar(JsonReader &in, HealthBarConfig &bar, const std::vector<std::string> &errors)
    {
        const Vec2f size = in.vec2("size", Vec2f{bar.width, bar.height});
        if (!(size.x > 0.f && size.y > 0.f))
            in.error("size", "width and height must be > 0");
        else
        {
            bar.width = size.x;
            bar.height = size.y;
        }
        bar.border = in.optional("border", bar.border);
        if (bar.border < 0.f)
            in.error("border", "must be >= 0");
        bar.margin = in.optional("margin", bar.margin);
        bar.easeRate = in.optional("easeRate", bar.easeRate);
        if (!(bar.easeRate > 0.f))
            in.error("easeRate", "must be > 0");
        bar.highAbove = in.optional("highAbove", bar.highAbove);
        bar.midAbove = in.optional("midAbove", bar.midAbove);
        if (!(bar.midAbove >= 0.f && bar.midAbove <= bar.highAbove && bar.highAbove <= 1.f))
            in.error("midAbove", "needs 0 <= midAbove <= highAbove <= 1");

        if (in.contains("colors"))
        {
            JsonReader colors = in.child("colors");
            if (colors.ok())
            {
                bar.borderColor = readColor(colors, "border", bar.borderColor, errors);
                bar.background = readColor(colors, "background", bar.background, errors);
                bar.high = readColor(colors, "high", bar.high, errors);
                bar.mid = readColor(colors, "mid", bar.mid, errors);
                bar.low = readColor(colors, "low", bar.low, errors);
            }
            colors.finish();
        }
    }

    void readAimMarker(JsonReader &in, AimMarkerConfig &marker, const std::vector<std::string> &errors)
    {
        const Vec2f size = in.vec2("size", Vec2f{marker.width, marker.height});
        if (!(size.x > 0.f && size.y > 0.f))
            in.error("size", "width and height must be > 0");
        else
        {
            marker.width = size.x;
            marker.height = size.y;
        }
        marker.color = readColor(in, "color", marker.color, errors);
    }

    void readEvolution(JsonReader &in, EvolutionConfig &evolution)
    {
        // A duration that may be 0, or one that must be > 0.
        auto seconds = [&in](std::string_view key, float &value, bool positive)
        {
            const float read = in.optional(key, value);
            if (positive ? read > 0.f : read >= 0.f)
                value = read;
            else
                in.error(key, positive ? "must be > 0" : "must be >= 0");
        };
        seconds("fadeIn", evolution.fadeIn, false);
        const int swaps = in.optional("swaps", evolution.swaps);
        if (swaps >= 1)
            evolution.swaps = swaps;
        else
            in.error("swaps", "must be >= 1");
        seconds("firstInterval", evolution.firstInterval, true);
        seconds("speedUp", evolution.speedUp, true);
        seconds("hold", evolution.hold, false);
        seconds("fadeOut", evolution.fadeOut, false);
    }

    void readCameraShake(JsonReader &in, CameraShakeConfig &shake)
    {
        const engine::Range<float> strength = in.range("strength", shake.strength);
        if (strength.min >= 0.f)
            shake.strength = strength;
        else
            in.error("strength", "min must be >= 0");
        const float fullAt = in.optional("fullAt", shake.fullAt);
        if (fullAt > 0.f && fullAt <= 1.f)
            shake.fullAt = fullAt;
        else
            in.error("fullAt", "must be > 0 and <= 1");
        const float duration = in.optional("duration", shake.duration);
        if (duration >= 0.f)
            shake.duration = duration;
        else
            in.error("duration", "must be >= 0");
    }

    void readDropBounce(JsonReader &in, DropBounceConfig &bounce)
    {
        const float height = in.optional("height", bounce.height);
        if (height >= 0.f)
            bounce.height = height;
        else
            in.error("height", "must be >= 0");
        const float airTime = in.optional("airTime", bounce.airTime);
        if (airTime >= 0.f)
            bounce.airTime = airTime;
        else
            in.error("airTime", "must be >= 0");
        const int bounces = in.optional("bounces", bounce.bounces);
        if (bounces >= 0)
            bounce.bounces = bounces;
        else
            in.error("bounces", "must be >= 0");
        const float speedKept = in.optional("speedKept", bounce.speedKept);
        if (speedKept > 0.f && speedKept <= 1.f)
            bounce.speedKept = speedKept;
        else
            in.error("speedKept", "must be > 0 and <= 1");
    }

    // "battle": the attack buffer, Hurt, the blink of a faint, the flash of a hit, how several opponents share the fight, the area's margin, the
    // times of a battle with a venue and the length of an Ending.
    void readBattle(JsonReader &in, BattleTuning &battle)
    {
        const auto positive = [&in](const char *key, float &value)
        {
            const float given = in.optional(key, value);
            if (given > 0.f)
                value = given;
            else
                in.error(key, "must be > 0");
            return given > 0.f;
        };
        const auto atLeastOne = [&in](const char *key, int &value)
        {
            const int given = in.optional(key, value);
            if (given >= 1)
                value = given;
            else
                in.error(key, "must be >= 1");
        };
        const auto notNegative = [&in](const char *key, float &value)
        {
            const float given = in.optional(key, value);
            if (given >= 0.f)
                value = given;
            else
                in.error(key, "must be >= 0");
        };
        positive("attackBuffer", battle.attackBuffer);
        positive("hurtTime", battle.hurtTime);
        positive("faintBlink", battle.faintBlink);
        notNegative("hitFlash", battle.hitFlash);
        atLeastOne("attackers", battle.attackers);
        const bool circle = positive("circle", battle.circle);
        const bool reserve = positive("reserveCircle", battle.reserveCircle);
        if (circle && reserve && battle.reserveCircle <= battle.circle)
            in.error("reserveCircle", "must be > circle");
        const engine::Range<float> rest = in.range("rest", battle.rest);
        if (rest.min > 0.f)
            battle.rest = rest;
        else
            in.error("rest", "min must be > 0");
        const std::vector<int> weights = in.numbers<int>("slotWeights", battle.slotWeights.size(), battle.slotWeights.size(),
                                                         {battle.slotWeights.begin(), battle.slotWeights.end()});
        if (std::ranges::all_of(weights, [](int weight) { return weight >= 1; }))
            std::ranges::copy(weights, battle.slotWeights.begin());
        else
            in.error("slotWeights", "each must be >= 1");
        atLeastOne("aimAheadLevel", battle.aimAheadLevel);
        positive("areaMargin", battle.areaMargin);
        notNegative("fade", battle.fade);
        positive("sendOut", battle.sendOut);
        notNegative("ending", battle.ending);
    }

    // Every value > 0.
    void readMovement(JsonReader &in, MovementConfig &movement)
    {
        auto positive = [&in](std::string_view key, float &value)
        {
            const float read = in.optional(key, value);
            if (read > 0.f)
                value = read;
            else
                in.error(key, "must be > 0");
        };
        positive("playerSpeed", movement.playerSpeed);
        positive("npcSpeed", movement.npcSpeed);
        positive("sprintMultiplier", movement.sprintMultiplier);
    }

    // Every value > 0, and low below height (a top between them couldn't be
    // told apart from either, D82).
    void readJump(JsonReader &in, JumpConfig &jump)
    {
        auto positive = [&in](std::string_view key, float &value)
        {
            const float read = in.optional(key, value);
            if (read > 0.f)
                value = read;
            else
                in.error(key, "must be > 0");
        };
        positive("height", jump.height);
        positive("airTime", jump.airTime);
        positive("low", jump.low);
        positive("buffer", jump.buffer);
        positive("recovery", jump.recovery);
        if (!(jump.low < jump.height))
            in.error("low", "must be below height");
    }

    // Heights, ease and period > 0, the bob >= 0, the battle's height below
    // the cruise's (D111, D114).
    void readFlight(JsonReader &in, FlightConfig &flight)
    {
        auto read = [&in](std::string_view key, float &value, bool zeroAllowed)
        {
            const float got = in.optional(key, value);
            if (zeroAllowed ? got >= 0.f : got > 0.f)
                value = got;
            else
                in.error(key, zeroAllowed ? "must be >= 0" : "must be > 0");
        };
        read("height", flight.height, false);
        read("battleHeight", flight.battleHeight, false);
        read("ease", flight.ease, false);
        read("bob", flight.bob, true);
        read("bobPeriod", flight.bobPeriod, false);
        if (!(flight.battleHeight < flight.height))
            in.error("battleHeight", "must be below height");
    }

    // Both keys required, neither empty: what they name is checked later.
    void readShadow(JsonReader &in, ShadowConfig &shadow, const std::vector<std::string> &errors)
    {
        auto name = [&](std::string_view key, std::string &value)
        {
            const std::size_t before = errors.size();
            const auto read = in.required<std::string>(key);
            if (errors.size() != before) // missing or not a string: already reported
                return;
            if (read.empty())
                in.error(key, "must not be empty");
            else
                value = read;
        };
        name("sheet", shadow.sheet);
        name("frame", shadow.frame);
    }

    // The item is required; that it exists is checked later.
    void readTeamDrops(JsonReader &in, TeamDropConfig &drops, const std::vector<std::string> &errors)
    {
        const std::size_t before = errors.size();
        const auto item = in.required<std::string>("item");
        if (errors.size() == before && item.empty()) // else missing or not a string: already reported
            in.error("item", "must not be empty");
        drops.item = item;
        const int perLevel = in.optional("perLevel", drops.perLevel);
        if (perLevel >= 1)
            drops.perLevel = perLevel;
        else
            in.error("perLevel", "must be >= 1");
        const float chance = in.optional("chance", drops.chance);
        if (chance > 0.f && chance <= 1.f)
            drops.chance = chance;
        else
            in.error("chance", "must be > 0 and <= 1");
    }

    // The item is required; that it exists is checked later.
    void readCapture(JsonReader &in, CaptureConfig &capture, const std::vector<std::string> &errors)
    {
        const std::size_t before = errors.size();
        const auto item = in.required<std::string>("item");
        if (errors.size() == before && item.empty()) // else missing or not a string: already reported
            in.error("item", "must not be empty");
        capture.item = item;
        const auto number = [&in](std::string_view key, float &value, bool zeroAllowed)
        {
            const float given = in.optional(key, value);
            if (zeroAllowed ? given >= 0.f : given > 0.f)
                value = given;
            else
                in.error(key, zeroAllowed ? "must be >= 0" : "must be > 0");
        };
        number("range", capture.range, false);
        number("speed", capture.speed, false);
        number("arc", capture.arc, true);
        number("spin", capture.spin, true);
        number("flash", capture.flash, true);
    }

    // [width, height], each > 0, into the two values; they stay if it is absent or wrong.
    void readSize(JsonReader &in, std::string_view key, float &width, float &height)
    {
        const Vec2f size = in.vec2(key, Vec2f{width, height});
        if (!(size.x > 0.f && size.y > 0.f))
            in.error(key, "width and height must be > 0");
        else
        {
            width = size.x;
            height = size.y;
        }
    }

    // A length >= 0.
    void readLength(JsonReader &in, std::string_view key, float &value)
    {
        const float given = in.optional(key, value);
        if (given >= 0.f)
            value = given;
        else
            in.error(key, "must be >= 0");
    }

    // What both parts of the HUD have: "margin", [x, y], each >= 0, and "textSize", an integer > 0.
    void readPlacement(JsonReader &in, float &marginX, float &marginY, unsigned int &textSize)
    {
        const Vec2f margin = in.vec2("margin", Vec2f{marginX, marginY});
        if (!(margin.x >= 0.f && margin.y >= 0.f))
            in.error("margin", "must be >= 0");
        else
        {
            marginX = margin.x;
            marginY = margin.y;
        }
        const int size = in.optional("textSize", static_cast<int>(textSize));
        if (size > 0)
            textSize = static_cast<unsigned int>(size);
        else
            in.error("textSize", "must be > 0");
    }

    void readOpponentList(JsonReader &in, OpponentListConfig &list)
    {
        readPlacement(in, list.marginX, list.marginY, list.textSize);
        readLength(in, "gap", list.gap);
        readLength(in, "entryGap", list.entryGap);
        readSize(in, "barSize", list.barWidth, list.barHeight);
        const float alpha = in.optional("waitingAlpha", list.waitingAlpha);
        if (alpha > 0.f && alpha <= 1.f)
            list.waitingAlpha = alpha;
        else
            in.error("waitingAlpha", "must be > 0 and <= 1");
    }

    void readBattleArea(JsonReader &in, BattleAreaConfig &area, const std::vector<std::string> &errors)
    {
        readLength(in, "lineWidth", area.lineWidth);
        if (in.contains("colors"))
        {
            JsonReader colors = in.child("colors");
            if (colors.ok())
            {
                area.line = readColor(colors, "line", area.line, errors);
                area.fill = readColor(colors, "fill", area.fill, errors);
                area.outside = readColor(colors, "outside", area.outside, errors);
            }
            colors.finish();
        }
    }

    void readPlayerHud(JsonReader &in, PlayerHudConfig &hud, const std::vector<std::string> &errors)
    {
        readPlacement(in, hud.marginX, hud.marginY, hud.textSize);
        readLength(in, "gap", hud.gap);
        readSize(in, "hpBarSize", hud.hpBarWidth, hud.hpBarHeight);
        readSize(in, "barSize", hud.barWidth, hud.barHeight);
        readLength(in, "border", hud.border);

        if (in.contains("colors"))
        {
            JsonReader colors = in.child("colors");
            if (colors.ok())
            {
                hud.text = readColor(colors, "text", hud.text, errors);
                hud.borderColor = readColor(colors, "border", hud.borderColor, errors);
                hud.background = readColor(colors, "background", hud.background, errors);
                hud.fill = readColor(colors, "fill", hud.fill, errors);
            }
            colors.finish();
        }
    }
}

ContentManifest ContentManifestLoader::load(const IAssetResolver &resolver)
{
    const std::filesystem::path path = resolver.resolve(ContentManifest::kFile);
    const std::string file = path.generic_string();
    LOG_INFO(std::format("Loading content manifest: {}", file));
    const Result<nlohmann::json, AssetError> loaded = JsonMetadataSource{}.load(path);
    if (!loaded)
        throw AssetLoadException("ContentManifest: " + loaded.error().toString());

    std::vector<std::string> errors;
    ContentManifest manifest;
    JsonReader in(loaded.value(), "", errors);
    if (in.ok()) // else it isn't an object: there is nothing to read
    {
        manifest.startScene = in.required<std::string>("startScene");
        manifest.player = in.required<std::string>("player");
        JsonReader fonts = in.child("fonts");
        const auto font = fonts.required<std::string>("ui");
        if (fonts.ok())
        {
            if (const std::optional<std::string> problem = resolver.check(font))
                fonts.error("ui", *problem);
            manifest.uiFont = resolver.resolve(font);
        }
        fonts.finish();
        if (in.contains("healthBar"))
        {
            JsonReader bar = in.child("healthBar");
            if (bar.ok())
                readHealthBar(bar, manifest.healthBar, errors);
            bar.finish();
        }
        if (in.contains("experience"))
        {
            JsonReader experience = in.child("experience");
            if (experience.ok())
            {
                const float scale = experience.optional("scale", manifest.experience.scale);
                if (scale > 0.f)
                    manifest.experience.scale = scale;
                else
                    experience.error("scale", "must be > 0");
            }
            experience.finish();
        }
        if (in.contains("aimMarker"))
        {
            JsonReader marker = in.child("aimMarker");
            if (marker.ok())
                readAimMarker(marker, manifest.aimMarker, errors);
            marker.finish();
        }
        if (in.contains("evolution"))
        {
            JsonReader evolution = in.child("evolution");
            if (evolution.ok())
                readEvolution(evolution, manifest.evolution);
            evolution.finish();
        }
        if (in.contains("cameraShake"))
        {
            JsonReader shake = in.child("cameraShake");
            if (shake.ok())
                readCameraShake(shake, manifest.cameraShake);
            shake.finish();
        }
        if (in.contains("dropBounce"))
        {
            JsonReader bounce = in.child("dropBounce");
            if (bounce.ok())
                readDropBounce(bounce, manifest.dropBounce);
            bounce.finish();
        }
        if (in.contains("battle"))
        {
            JsonReader battle = in.child("battle");
            if (battle.ok())
                readBattle(battle, manifest.battle);
            battle.finish();
        }
        if (in.contains("movement"))
        {
            JsonReader movement = in.child("movement");
            if (movement.ok())
                readMovement(movement, manifest.movement);
            movement.finish();
        }
        if (in.contains("jump"))
        {
            JsonReader jump = in.child("jump");
            if (jump.ok())
                readJump(jump, manifest.jump);
            jump.finish();
        }
        if (in.contains("flight"))
        {
            JsonReader flight = in.child("flight");
            if (flight.ok())
                readFlight(flight, manifest.flight);
            flight.finish();
        }
        if (in.contains("shadow"))
        {
            JsonReader shadow = in.child("shadow");
            if (shadow.ok())
                readShadow(shadow, manifest.shadow, errors);
            shadow.finish();
        }
        if (in.contains("playerHud"))
        {
            JsonReader hud = in.child("playerHud");
            if (hud.ok())
                readPlayerHud(hud, manifest.playerHud, errors);
            hud.finish();
        }
        if (in.contains("opponentList"))
        {
            JsonReader list = in.child("opponentList");
            if (list.ok())
                readOpponentList(list, manifest.opponentList);
            list.finish();
        }
        if (in.contains("battleArea"))
        {
            JsonReader area = in.child("battleArea");
            if (area.ok())
                readBattleArea(area, manifest.battleArea, errors);
            area.finish();
        }
        if (in.contains("teamDrops"))
        {
            JsonReader drops = in.child("teamDrops");
            if (drops.ok())
                readTeamDrops(drops, manifest.teamDrops, errors);
            drops.finish();
        }
        if (in.contains("capture"))
        {
            JsonReader capture = in.child("capture");
            if (capture.ok())
                readCapture(capture, manifest.capture, errors);
            capture.finish();
        }
        in.finish();
    }
    if (errors.empty())
        return manifest;

    std::string message = std::format("ContentManifest: {} error{}:", errors.size(), errors.size() == 1 ? "" : "s");
    for (const std::string &error : errors)
        message += std::format("\n  {}: {}", file, error);
    throw AssetLoadException(message);
}

} // namespace pokemon_rpg
