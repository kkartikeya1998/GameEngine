#pragma once
#include <cstddef>
#include <span>
#include <string>

#include "engine/math/Vec2.h"
#include "engine/render/Color.h"
#include "engine/resources/ResourceHandles.h"

namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct PlayerHudConfig;

// Draws the line at a led team's next Pokemon (trainer_battle T06b, D152),
// "Charmander joins in!", or at the player's own next one (D231), "Go, Mareep!": in screen space at the top, centred, so not over the
// HUD or the list at the bottom, nor over the places where the sides start. A line for
// each one sent out at once. SendOutNotice keeps its time. Size, colour and
// margins are the player HUD's; on its layer, so the battle's fade and a menu's
// panels cover it.
// The maths is in pure functions so it can be tested without a renderer.
namespace SendOutNoticeRenderer
{
    // A notice being shown: a line for each of those sent out, and how far through
    // its time it is, 0 (just sent out) to 1 (gone).
    struct Notice
    {
        std::span<const std::string> lines;
        float progress = 0.f;
    };

    // An opponent's: "<name> joins in!".
    std::string text(const std::string &name);
    // The player's: "Go, <name>!".
    std::string ownText(const std::string &name);

    // The top left of line `line` (from 0), `width` px wide, on a `viewport`-sized
    // screen: centred, the first one `marginY` below the top edge, each next one
    // a line (textSize + gap) lower.
    engine::Vec2f position(engine::Vec2f viewport, float width, std::size_t line, const PlayerHudConfig &config);

    // The text's colour `progress` through the notice's time: the HUD's for the
    // first half, then fading to transparent at 1, as the level-up notice.
    engine::Color color(float progress, const PlayerHudConfig &config);

    // Submits `notice`; nothing if `font` isn't valid.
    void submit(engine::RenderSystem &renderSystem, engine::FontHandle font, const Notice &notice,
                const PlayerHudConfig &config);
}

} // namespace pokemon_rpg
