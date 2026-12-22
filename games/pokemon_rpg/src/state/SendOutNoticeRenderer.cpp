#include "pokemon_rpg/state/SendOutNoticeRenderer.h"

#include <format>

#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/state/OpponentListRenderer.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::FontHandle;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

std::string SendOutNoticeRenderer::text(const std::string &name)
{
    return std::format("{} joins in!", name);
}

std::string SendOutNoticeRenderer::ownText(const std::string &name)
{
    return std::format("Go, {}!", name);
}

Vec2f SendOutNoticeRenderer::position(Vec2f viewport, float width, std::size_t line, const PlayerHudConfig &config)
{
    const float step = static_cast<float>(config.textSize) + config.gap;
    return {(viewport.x - width) / 2.f, config.marginY + static_cast<float>(line) * step};
}

Color SendOutNoticeRenderer::color(float progress, const PlayerHudConfig &config)
{
    return OpponentListRenderer::faded(config.text, 2.f * (1.f - progress)); // clamps to 1
}

void SendOutNoticeRenderer::submit(RenderSystem &renderSystem, FontHandle font, const Notice &notice,
                                   const PlayerHudConfig &config)
{
    if (!font.valid())
        return;
    for (std::size_t i = 0; i < notice.lines.size(); ++i)
    {
        const std::string &line = notice.lines[i];
        const Vec2f at =
            position(renderSystem.viewportSize(), renderSystem.textWidth(font, line, config.textSize), i, config);
        renderSystem.submitText(RenderLayer::ScreenOverlay, 0.f, font, line, at.x, at.y, config.textSize,
                                color(notice.progress, config), /*screenSpace=*/true);
    }
}

} // namespace pokemon_rpg
