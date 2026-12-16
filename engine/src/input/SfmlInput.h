#pragma once

#include <optional>

#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>

#include "engine/input/Key.h"
#include "engine/input/WindowEvent.h"

namespace engine
{
// ---------------------------------------------------------------------------
// SFML → engine input translation (D35). Engine-private: only the SFML
// backend (SFMLRenderer, which owns the window) calls it.
// ---------------------------------------------------------------------------
namespace SfmlInput
{
    // Key::Unknown for SFML keys the engine has no Key for.
    Key toKey(sf::Keyboard::Key key);

    // nullopt for events the engine doesn't use (text entered, mouse buttons, ...).
    std::optional<WindowEvent> toWindowEvent(const sf::Event &event);
}

} // namespace engine
