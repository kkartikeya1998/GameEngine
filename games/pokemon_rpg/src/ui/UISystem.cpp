#include "pokemon_rpg/ui/UISystem.h"

#include <string>
#include <vector>
#include "pokemon_rpg/ui/TextWrap.h"
#include "pokemon_rpg/ui/UILayoutResolver.h"

namespace pokemon_rpg
{
namespace UISystem
{
    void render(const DialogueBoxData &box, engine::RenderSystem &renderSystem, engine::FontHandle font)
    {
        constexpr float kPadding = 12.f;
        constexpr unsigned int kTextSize = 24u;
        constexpr float kLineHeight = 30.f;
        constexpr engine::RenderLayer kUiLayer = engine::RenderLayer::UI;
        constexpr float kUiZ = 0.f;

        const UIRect rect =
            UILayoutResolver::resolve(box.layout, UILayoutResolver::viewportBounds(renderSystem.viewportSize()));

        renderSystem.submitRect(
            kUiLayer, kUiZ,
            rect.x, rect.y, rect.width, rect.height,
            engine::Color(0, 0, 0, 180),
            /*screenSpace=*/true); // semi-transparent backdrop

        float textY = rect.y + kPadding;

        if (!box.speaker.empty())
        {
            renderSystem.submitText(
                kUiLayer, kUiZ, font, box.speaker,
                rect.x + kPadding, textY,
                20u, engine::Color::Yellow, true);
            textY += 26.f; // reserve a line for the speaker name
        }

        const std::vector<std::string> lines =
            TextWrap::lines(box.text, rect.width - 2.f * kPadding, [&](const std::string &line)
                            { return renderSystem.textWidth(font, line, kTextSize); });
        for (const std::string &line : lines)
        {
            renderSystem.submitText(
                kUiLayer, kUiZ, font, line,
                rect.x + kPadding, textY,
                kTextSize, engine::Color::White, true);
            textY += kLineHeight;
        }
    }
} // namespace UISystem

} // namespace pokemon_rpg
