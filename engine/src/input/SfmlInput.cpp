#include "input/SfmlInput.h"

namespace engine
{
Key SfmlInput::toKey(sf::Keyboard::Key key)
{
    using K = sf::Keyboard::Key;
    switch (key)
    {
    case K::A: return Key::A;
    case K::B: return Key::B;
    case K::C: return Key::C;
    case K::D: return Key::D;
    case K::E: return Key::E;
    case K::F: return Key::F;
    case K::G: return Key::G;
    case K::H: return Key::H;
    case K::I: return Key::I;
    case K::J: return Key::J;
    case K::K: return Key::K;
    case K::L: return Key::L;
    case K::M: return Key::M;
    case K::N: return Key::N;
    case K::O: return Key::O;
    case K::P: return Key::P;
    case K::Q: return Key::Q;
    case K::R: return Key::R;
    case K::S: return Key::S;
    case K::T: return Key::T;
    case K::U: return Key::U;
    case K::V: return Key::V;
    case K::W: return Key::W;
    case K::X: return Key::X;
    case K::Y: return Key::Y;
    case K::Z: return Key::Z;

    case K::Num0: return Key::Num0;
    case K::Num1: return Key::Num1;
    case K::Num2: return Key::Num2;
    case K::Num3: return Key::Num3;
    case K::Num4: return Key::Num4;
    case K::Num5: return Key::Num5;
    case K::Num6: return Key::Num6;
    case K::Num7: return Key::Num7;
    case K::Num8: return Key::Num8;
    case K::Num9: return Key::Num9;

    case K::Left: return Key::Left;
    case K::Right: return Key::Right;
    case K::Up: return Key::Up;
    case K::Down: return Key::Down;

    case K::Enter: return Key::Enter;
    case K::Escape: return Key::Escape;
    case K::Space: return Key::Space;
    case K::Tab: return Key::Tab;
    case K::Backspace: return Key::Backspace;
    case K::LShift: return Key::LShift;
    case K::RShift: return Key::RShift;
    case K::LControl: return Key::LControl;
    case K::RControl: return Key::RControl;
    case K::LAlt: return Key::LAlt;
    case K::RAlt: return Key::RAlt;

    case K::F1: return Key::F1;
    case K::F2: return Key::F2;
    case K::F3: return Key::F3;
    case K::F4: return Key::F4;
    case K::F5: return Key::F5;
    case K::F6: return Key::F6;
    case K::F7: return Key::F7;
    case K::F8: return Key::F8;
    case K::F9: return Key::F9;
    case K::F10: return Key::F10;
    case K::F11: return Key::F11;
    case K::F12: return Key::F12;

    default: return Key::Unknown;
    }
}

MouseButton SfmlInput::toMouseButton(sf::Mouse::Button button)
{
    switch (button)
    {
    case sf::Mouse::Button::Left: return MouseButton::Left;
    case sf::Mouse::Button::Right: return MouseButton::Right;
    case sf::Mouse::Button::Middle: return MouseButton::Middle;
    default: return MouseButton::Unknown;
    }
}

std::optional<WindowEvent> SfmlInput::toWindowEvent(const sf::Event &event)
{
    if (event.is<sf::Event::Closed>())
        return WindowEvent::Closed{};
    if (event.is<sf::Event::FocusLost>())
        return WindowEvent::FocusLost{};
    if (event.is<sf::Event::FocusGained>())
        return WindowEvent::FocusGained{};
    if (const auto *pressed = event.getIf<sf::Event::KeyPressed>())
        return WindowEvent::KeyPressed{toKey(pressed->code)};
    if (const auto *released = event.getIf<sf::Event::KeyReleased>())
        return WindowEvent::KeyReleased{toKey(released->code)};
    if (const auto *clicked = event.getIf<sf::Event::MouseButtonPressed>())
        return WindowEvent::MousePressed{toMouseButton(clicked->button)};
    if (const auto *let = event.getIf<sf::Event::MouseButtonReleased>())
        return WindowEvent::MouseReleased{toMouseButton(let->button)};
    if (const auto *moved = event.getIf<sf::Event::MouseMoved>())
        return WindowEvent::MouseMoved{Vec2i{moved->position.x, moved->position.y}};
    if (const auto *resized = event.getIf<sf::Event::Resized>())
        return WindowEvent::Resized{Vec2u{resized->size.x, resized->size.y}};
    return std::nullopt;
}

} // namespace engine
