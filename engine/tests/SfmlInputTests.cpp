// SfmlInput: the engine-private SFML → engine key and event mapping (S25, D35).

#include <doctest/doctest.h>

#include <array>

#include "input/SfmlInput.h"

namespace engine
{
TEST_CASE("SfmlInput: every engine key is produced by exactly one SFML key")
{
    std::array<int, kKeyCount> hits{};
    for (unsigned code = 0; code < sf::Keyboard::KeyCount; ++code)
    {
        const Key key = SfmlInput::toKey(static_cast<sf::Keyboard::Key>(code));
        ++hits[static_cast<std::size_t>(key)];
    }
    for (std::size_t k = 1; k < kKeyCount; ++k) // 0 is Unknown
    {
        INFO("engine key index " << k);
        CHECK(hits[k] == 1);
    }

    CHECK(SfmlInput::toKey(sf::Keyboard::Key::A) == Key::A);
    CHECK(SfmlInput::toKey(sf::Keyboard::Key::Z) == Key::Z);
    CHECK(SfmlInput::toKey(sf::Keyboard::Key::Num7) == Key::Num7);
    CHECK(SfmlInput::toKey(sf::Keyboard::Key::Escape) == Key::Escape);
    CHECK(SfmlInput::toKey(sf::Keyboard::Key::LShift) == Key::LShift);
    CHECK(SfmlInput::toKey(sf::Keyboard::Key::F5) == Key::F5);
    CHECK(SfmlInput::toKey(sf::Keyboard::Key::Numpad1) == Key::Unknown);
    CHECK(SfmlInput::toKey(sf::Keyboard::Key::Unknown) == Key::Unknown);
}

TEST_CASE("SfmlInput: window events are translated and unused ones dropped")
{
    sf::Event::KeyPressed sfPressed{};
    sfPressed.code = sf::Keyboard::Key::I;
    const auto pressed = SfmlInput::toWindowEvent(sf::Event(sfPressed));
    REQUIRE(pressed);
    REQUIRE(pressed->getIf<WindowEvent::KeyPressed>());
    CHECK(pressed->getIf<WindowEvent::KeyPressed>()->key == Key::I);

    sf::Event::KeyReleased sfReleased{};
    sfReleased.code = sf::Keyboard::Key::Space;
    const auto released = SfmlInput::toWindowEvent(sf::Event(sfReleased));
    REQUIRE(released);
    REQUIRE(released->getIf<WindowEvent::KeyReleased>());
    CHECK(released->getIf<WindowEvent::KeyReleased>()->key == Key::Space);

    const auto lost = SfmlInput::toWindowEvent(sf::Event(sf::Event::FocusLost{}));
    REQUIRE(lost);
    CHECK(lost->is<WindowEvent::FocusLost>());

    const auto closed = SfmlInput::toWindowEvent(sf::Event(sf::Event::Closed{}));
    REQUIRE(closed);
    CHECK(closed->is<WindowEvent::Closed>());

    sf::Event::MouseMoved sfMoved{};
    sfMoved.position = {12, 34};
    const auto moved = SfmlInput::toWindowEvent(sf::Event(sfMoved));
    REQUIRE(moved);
    REQUIRE(moved->getIf<WindowEvent::MouseMoved>());
    CHECK(moved->getIf<WindowEvent::MouseMoved>()->position == Vec2i{12, 34});

    sf::Event::MouseButtonPressed sfClicked{};
    sfClicked.button = sf::Mouse::Button::Right;
    const auto clicked = SfmlInput::toWindowEvent(sf::Event(sfClicked));
    REQUIRE(clicked);
    REQUIRE(clicked->getIf<WindowEvent::MousePressed>());
    CHECK(clicked->getIf<WindowEvent::MousePressed>()->button == MouseButton::Right);

    sf::Event::MouseButtonReleased sfLet{};
    sfLet.button = sf::Mouse::Button::Extra1; // none of the engine's
    const auto let = SfmlInput::toWindowEvent(sf::Event(sfLet));
    REQUIRE(let);
    REQUIRE(let->getIf<WindowEvent::MouseReleased>());
    CHECK(let->getIf<WindowEvent::MouseReleased>()->button == MouseButton::Unknown);

    CHECK_FALSE(SfmlInput::toWindowEvent(sf::Event(sf::Event::TextEntered{U'a'})));
}

} // namespace engine
