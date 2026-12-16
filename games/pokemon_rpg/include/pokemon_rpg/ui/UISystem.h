// UISystem.h
#pragma once
#include "pokemon_rpg/ui/Panel.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/DialogueBoxData.h"
#include "pokemon_rpg/ui/TextWrap.h"
#include "pokemon_rpg/ui/UILayoutResolver.h"
#include "engine/render/Color.h"
#include "engine/render/RenderSystem.h"
#include "engine/resources/ResourceHandles.h"

namespace pokemon_rpg
{
// Stateless navigation + rendering for UI data structs — mirrors MovementSystem's free-function pattern
namespace UISystem
{
    // Moves selectedIndex and fires the selected option's command on confirm
    template <typename ActionContext>
    void HandleNavigation(Panel<ActionContext> &panel, const MenuContext &nav, ActionContext &actionCtx)
    {
        const int optionCount = static_cast<int>(panel.options.size());
        if (optionCount == 0)
            return; // nothing to navigate

        if (nav.navigateDown)
            panel.selectedIndex = (panel.selectedIndex + 1) % optionCount; // wrap to top

        if (nav.navigateUp)
            panel.selectedIndex = (panel.selectedIndex - 1 + optionCount) % optionCount; // wrap to bottom

        if (nav.confirm)
            panel.options[panel.selectedIndex].command->execute(actionCtx); // delegate to bound action
    }

    // Draws panel background and each option, highlighting the current selection
    template <typename ActionContext>
    void Render(const Panel<ActionContext> &panel, engine::RenderSystem &renderSystem, engine::FontHandle font)
    {
        const UIRect rect = UILayoutResolver::Resolve(
            panel.layout, UILayoutResolver::viewportBounds(renderSystem.viewportSize())); // layout math ends here — everything below is pure drawing

        renderSystem.submitRect(
            engine::RenderLayer::ScreenOverlay, 1.f,
            rect.x, rect.y, rect.width, rect.height,
            engine::Color(0, 0, 0, 200),
            /*screenSpace=*/true); // panel backdrop, above whatever tint the caller drew first

        const float paddingX = 20.f;
        const float paddingY = 20.f;
        const float lineHeight = 28.f;

        if (!panel.title.empty())
        {
            renderSystem.submitText(
                engine::RenderLayer::ScreenOverlay, 2.f, font, panel.title,
                rect.x + paddingX, rect.y + paddingY,
                24u, engine::Color::White, true); // title line
        }

        const float listStartY = rect.y + paddingY + (panel.title.empty() ? 0.f : lineHeight);

        for (int i = 0; i < static_cast<int>(panel.options.size()); ++i)
        {
            const bool selected = (i == panel.selectedIndex);
            const std::string prefix = selected ? "> " : "  ";                       // cursor marker
            const engine::Color color = selected ? engine::Color::Yellow : engine::Color::White; // highlight selection

            renderSystem.submitText(
                engine::RenderLayer::ScreenOverlay, 2.f, font, prefix + panel.options[i].label,
                rect.x + paddingX, listStartY + i * lineHeight,
                20u, color, true); // one line per option
        }
    }

    // Draws dialogue box background, optional speaker line, and body text,
    // wrapped by words to the box's width inside its padding.
    inline void Render(const DialogueBoxData &box, engine::RenderSystem &renderSystem, engine::FontHandle font)
    {
        constexpr float kPadding = 12.f;
        constexpr unsigned int kTextSize = 24u;
        constexpr float kLineHeight = 30.f;
        constexpr engine::RenderLayer kUiLayer = engine::RenderLayer::UI;
        constexpr float kUiZ = 0.f;

        const UIRect rect =
            UILayoutResolver::Resolve(box.layout, UILayoutResolver::viewportBounds(renderSystem.viewportSize()));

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

    // Default "back = pop this state" behavior. Returns true if it fired, so the
    // caller's Update() can return early. A state that
    // needs different back behavior (e.g. closing a submenu instead of popping
    // the whole state) just skips this and handles nav.cancel itself.
    template <typename State>
    bool HandleDefaultBack(const MenuContext &nav, engine::StateMachine<State> &stateMachine)
    {
        if (nav.cancel)
        {
            stateMachine.Pop();
            return true;
        }
        return false;
    }
}

} // namespace pokemon_rpg
