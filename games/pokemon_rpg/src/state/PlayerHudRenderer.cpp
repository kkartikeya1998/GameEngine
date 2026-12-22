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
#include "pokemon_rpg/ecs/battle/HealthBarSystem.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::Color;
using engine::EntityID;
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

PlayerHudRenderer::HudLayout PlayerHudRenderer::layout(Vec2f viewport, float hpFraction, float expFraction,
                                                       const PlayerHudConfig &config)
{
    // From the bottom up.
    const float expTop = viewport.y - config.marginY - config.barHeight - 2.f * config.border;
    const float hpTop = expTop - config.gap - config.hpBarHeight - 2.f * config.border;
    const Vec2f text{config.marginX, hpTop - config.gap - static_cast<float>(config.textSize)};
    return HudLayout{
        text,
        HudBar::at({config.marginX, hpTop}, {config.hpBarWidth, config.hpBarHeight}, config.border, hpFraction),
        HudBar::at({config.marginX, expTop}, {config.barWidth, config.barHeight}, config.border, expFraction)};
}

std::string PlayerHudRenderer::teamText(std::size_t able, std::size_t size)
{
    return std::format("Team {}/{}", able, size);
}

Vec2f PlayerHudRenderer::teamPosition(Vec2f viewport, const PlayerHudConfig &config)
{
    return {config.marginX + std::max(config.hpBarWidth, config.barWidth) + 2.f * config.border + kTeamGap,
            viewport.y - config.marginY - static_cast<float>(config.textSize)};
}

void PlayerHudRenderer::submitTeam(RenderSystem &renderSystem, FontHandle font, std::size_t able, std::size_t size,
                                   const PlayerHudConfig &config)
{
    if (!font.valid() || size < 2)
        return;
    const Vec2f at = teamPosition(renderSystem.viewportSize(), config);
    renderSystem.submitText(RenderLayer::ScreenOverlay, 0.f, font, teamText(able, size), at.x, at.y, config.textSize,
                            config.text, /*screenSpace=*/true);
}

void PlayerHudRenderer::submit(RenderSystem &renderSystem, const Registry &registry, const AssetDatabase &assets,
                               EntityID player, FontHandle font, const PlayerHudConfig &config,
                               const HealthBarConfig &healthBar, std::optional<Notice> notice)
{
    if (!registry.alive(player))
        return;
    const auto *creature = registry.get<CreatureComponent>(player);
    if (!creature || !creature->species.valid())
        return;
    const Species &species = assets.get(creature->species);
    const auto *experience = registry.get<ExperienceComponent>(player);
    const float exp = experience ? expFraction(species.growth, creature->level, experience->exp) : 0.f;
    const auto *health = registry.get<HealthComponent>(player);
    const float hp = health ? HealthBarSystem::targetOf(*health) : 0.f;
    const HudLayout hud = layout(renderSystem.viewportSize(), hp, exp, config);

    constexpr RenderLayer layer = RenderLayer::ScreenOverlay; // the bars' too, all at z 0: the bars are drawn before the texts (SortKey)
    hud.hp.submit(renderSystem, config.borderColor, config.background, HealthBarRenderer::fillColor(hp, healthBar));
    hud.exp.submit(renderSystem, config.borderColor, config.background, config.fill);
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
