#include "pokemon_rpg/state/PlayerHudRenderer.h"

#include <algorithm>
#include <format>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/Experience.h"
#include "pokemon_rpg/ecs/battle/ExperienceComponent.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::Color;
using engine::EntityID;
using engine::FloatRect;
using engine::FontHandle;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

float PlayerHudRenderer::expFraction(Growth growth, int level, int exp)
{
    if (level >= Experience::kMaxLevel)
        return 1.f;
    const int start = Experience::at(growth, level);
    const int next = Experience::at(growth, level + 1);
    if (next <= start)
        return 1.f;
    return std::clamp(static_cast<float>(exp - start) / static_cast<float>(next - start), 0.f, 1.f);
}

std::string PlayerHudRenderer::label(const std::string &name, int level)
{
    return std::format("{}  Lv. {}", name, level);
}

std::string PlayerHudRenderer::noticeText(int level)
{
    return std::format("Lv. {}!", level);
}

Vec2f PlayerHudRenderer::noticePosition(const HudLayout &hud, float progress, const PlayerHudConfig &config)
{
    const float rise = std::clamp(progress, 0.f, 1.f) * kNoticeRise;
    return {hud.text.x, hud.text.y - config.gap - static_cast<float>(config.textSize) - rise};
}

Color PlayerHudRenderer::noticeColor(float progress)
{
    // Opaque for the first half, then a linear fade.
    const float alpha = std::clamp(2.f * (1.f - progress), 0.f, 1.f);
    return Color{255, 215, 64, static_cast<std::uint8_t>(255.f * alpha)};
}

PlayerHudRenderer::HudLayout PlayerHudRenderer::layout(Vec2f viewport, float fraction, const PlayerHudConfig &config)
{
    const Vec2f barTopLeft{config.marginX + config.border,
                           viewport.y - config.marginY - config.border - config.barHeight};
    const FloatRect border{{config.marginX, barTopLeft.y - config.border},
                           {config.barWidth + 2.f * config.border, config.barHeight + 2.f * config.border}};
    const float fillWidth = std::clamp(fraction, 0.f, 1.f) * config.barWidth;
    const Vec2f text{config.marginX, border.position.y - config.gap - static_cast<float>(config.textSize)};
    return HudLayout{text, border, FloatRect{barTopLeft, {config.barWidth, config.barHeight}},
                     FloatRect{barTopLeft, {fillWidth, config.barHeight}}};
}

void PlayerHudRenderer::submit(RenderSystem &renderSystem, const Registry &registry, const AssetDatabase &assets,
                               EntityID player, FontHandle font, const PlayerHudConfig &config,
                               std::optional<Notice> notice)
{
    if (!registry.alive(player))
        return;
    const auto *creature = registry.get<CreatureComponent>(player);
    if (!creature || !creature->species.valid())
        return;
    const Species &species = assets.get(creature->species);
    const auto *experience = registry.get<ExperienceComponent>(player);
    const float fraction =
        experience ? expFraction(species.growth, creature->level, experience->exp) : 0.f;
    const HudLayout hud = layout(renderSystem.viewportSize(), fraction, config);

    // Same layer and z for every part: they draw in submission order, outline first.
    constexpr RenderLayer layer = RenderLayer::ScreenOverlay;
    if (config.border > 0.f)
        renderSystem.submitRect(layer, 0.f, hud.border.position.x, hud.border.position.y, hud.border.size.x,
                                hud.border.size.y, config.borderColor, /*screenSpace=*/true);
    renderSystem.submitRect(layer, 0.f, hud.background.position.x, hud.background.position.y,
                            hud.background.size.x, hud.background.size.y, config.background, /*screenSpace=*/true);
    if (hud.fill.size.x > 0.f)
        renderSystem.submitRect(layer, 0.f, hud.fill.position.x, hud.fill.position.y, hud.fill.size.x,
                                hud.fill.size.y, config.fill, /*screenSpace=*/true);
    if (font.valid())
        renderSystem.submitText(layer, 0.f, font, label(species.name, creature->level), hud.text.x, hud.text.y,
                                config.textSize, config.text, /*screenSpace=*/true);
    if (font.valid() && notice)
    {
        const Vec2f at = noticePosition(hud, notice->progress, config);
        renderSystem.submitText(layer, 0.f, font, noticeText(notice->level), at.x, at.y, config.textSize,
                                noticeColor(notice->progress), /*screenSpace=*/true);
    }
}

} // namespace pokemon_rpg
