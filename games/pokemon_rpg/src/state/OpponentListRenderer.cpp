#include "pokemon_rpg/state/OpponentListRenderer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/domain/battle/BattleDirector.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/HealthBarSystem.h"
#include "pokemon_rpg/ecs/health/HealthComponent.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::Color;
using engine::FontHandle;
using engine::Registry;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

std::vector<OpponentListRenderer::EntryLayout> OpponentListRenderer::layout(Vec2f viewport,
                                                                            std::span<const float> hpFractions,
                                                                            float borderWidth,
                                                                            const OpponentListConfig &config)
{
    const float left = viewport.x - config.marginX - config.barWidth - 2.f * borderWidth;
    const float textHeight = static_cast<float>(config.textSize) + config.gap;
    const float entryHeight = textHeight + config.barHeight + 2.f * borderWidth;
    const float step = entryHeight + config.entryGap;
    const float lastTop = viewport.y - config.marginY - entryHeight;

    std::vector<EntryLayout> entries;
    entries.reserve(hpFractions.size());
    for (std::size_t i = 0; i < hpFractions.size(); ++i)
    {
        const float top = lastTop - static_cast<float>(hpFractions.size() - 1 - i) * step;
        entries.push_back(EntryLayout{{left, top},
                                      HudBar::at({left, top + textHeight}, {config.barWidth, config.barHeight},
                                                 borderWidth, hpFractions[i])});
    }
    return entries;
}

Color OpponentListRenderer::faded(Color color, float alpha)
{
    const float opacity = static_cast<float>(color.a) * std::clamp(alpha, 0.f, 1.f);
    return Color{color.r, color.g, color.b, static_cast<std::uint8_t>(opacity)};
}

void OpponentListRenderer::submit(RenderSystem &renderSystem, const Registry &registry, const AssetDatabase &assets,
                                  std::span<const Opponent> opponents, FontHandle font, const GameConfig &config)
{
    struct Entry
    {
        std::string label;
        float alpha;
    };
    std::vector<Entry> entries;
    std::vector<float> fractions;
    for (const Opponent &opponent : opponents)
    {
        const auto *creature = registry.get<CreatureComponent>(opponent.id); // none once it is destroyed
        if (!creature || !creature->species.valid())
            continue;
        const auto *health = registry.get<HealthComponent>(opponent.id);
        entries.push_back({PlayerHudRenderer::label(assets.get(creature->species).name, creature->level),
                           opponent.fighting ? 1.f : config.opponentList.waitingAlpha});
        fractions.push_back(health ? HealthBarSystem::targetOf(*health) : 0.f);
    }
    if (entries.empty())
        return;

    const PlayerHudConfig &look = config.playerHud;
    const std::vector<EntryLayout> places =
        layout(renderSystem.viewportSize(), fractions, look.border, config.opponentList);
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        const float alpha = entries[i].alpha;
        places[i].bar.submit(renderSystem, faded(look.borderColor, alpha), faded(look.background, alpha),
                             faded(HealthBarRenderer::fillColor(fractions[i], config.battle.healthBar), alpha));
        if (font.valid())
            renderSystem.submitText(RenderLayer::ScreenOverlay, 0.f, font, entries[i].label, places[i].text.x,
                                    places[i].text.y, config.opponentList.textSize, faded(look.text, alpha),
                                    /*screenSpace=*/true);
    }
}

} // namespace pokemon_rpg
