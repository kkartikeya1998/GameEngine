#pragma once
#include "pokemon_rpg/ui/Panel.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/DialogueBoxData.h"
#include "pokemon_rpg/ui/UILayoutResolver.h"
#include "engine/render/Color.h"
#include "engine/render/RenderSystem.h"
#include "engine/state/StateMachine.h"
#include "engine/resources/ResourceHandles.h"

namespace pokemon_rpg
{
/// @file
/// Stateless navigation and rendering for the UI data structs (Panel,
/// DialogueBoxData), as free functions like the ECS systems. Everything is
/// drawn in screen space; a layout is resolved against the viewport each call.

/// Menu navigation and drawing for panels and dialogue boxes.
namespace UISystem
{
    /// Moves `panel.selectedIndex` down or up (wrapping), then on confirm
    /// executes the selected option's command with `actionCtx`. Does nothing
    /// for a panel with no options.
    template <typename ActionContext>
    void handleNavigation(Panel<ActionContext> &panel, const MenuContext &nav, ActionContext &actionCtx)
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

    /// Submits the panel's backdrop, its title (if any) and one line per
    /// option, the selected one marked and highlighted, on
    /// RenderLayer::ScreenOverlay.
    template <typename ActionContext>
    void render(const Panel<ActionContext> &panel, engine::RenderSystem &renderSystem, engine::FontHandle font)
    {
        const UIRect rect = UILayoutResolver::resolve(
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

    /// Submits the dialogue box's backdrop, its speaker line (if any) and its
    /// text, wrapped by words to the box's width inside its padding
    /// (TextWrap::lines, measured with RenderSystem::textWidth), on
    /// RenderLayer::UI.
    void render(const DialogueBoxData &box, engine::RenderSystem &renderSystem, engine::FontHandle font);

    /// The default "back = pop this state": on `nav.cancel`, pops the top of
    /// `stateMachine` (deferred to the end of its update) and returns true, so
    /// the caller's update() can return early. A state that needs a different
    /// back (e.g. closing a submenu instead of popping the whole state) skips
    /// this and handles nav.cancel itself.
    template <typename State>
    bool handleDefaultBack(const MenuContext &nav, engine::StateMachine<State> &stateMachine)
    {
        if (nav.cancel)
        {
            stateMachine.pop();
            return true;
        }
        return false;
    }
}

} // namespace pokemon_rpg
