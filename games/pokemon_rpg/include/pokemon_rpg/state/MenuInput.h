#pragma once
#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/ui/MenuCommands.h"

namespace pokemon_rpg
{
// Shared key-binding recipes for menu-driven states — keeps Up/Down/Select/Back
// wiring in one place instead of copy-pasted into every state constructor.
namespace MenuInput
{
    // Binds navigation (Up/Down) and one Select key. Call BindBackKey separately —
    // states differ on how many/which back keys they want (Pause: Escape only;
    // Inventory: Escape + I), so it's not folded into this one call.
    inline void BindDefaults(engine::KeyBindings<MenuContext> &bindings, engine::Key selectKey = engine::Key::Enter, engine::Key escapeKey = engine::Key::Escape)
    {
        bindings.bind(engine::Key::Up, std::make_shared<NavigateUpCommand>(), engine::TriggerMode::Press);
        bindings.bind(engine::Key::Down, std::make_shared<NavigateDownCommand>(), engine::TriggerMode::Press);
        bindings.bind(selectKey, std::make_shared<ConfirmCommand>(), engine::TriggerMode::Press);
        bindings.bind(escapeKey, std::make_shared<CancelCommand>(), engine::TriggerMode::Press);
    }

    inline void BindBackKey(engine::KeyBindings<MenuContext> &bindings, engine::Key backKey)
    {
        bindings.bind(backKey, std::make_shared<CancelCommand>(), engine::TriggerMode::Press);
    }
}

} // namespace pokemon_rpg
