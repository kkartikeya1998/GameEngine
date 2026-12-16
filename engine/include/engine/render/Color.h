#pragma once

#include <cstdint>

namespace engine
{
// ---------------------------------------------------------------------------
// Color — 8-bit RGBA, alpha 255 = opaque. The engine's colour type for draw
// requests and components; SFMLRenderer converts it (D34).
// ---------------------------------------------------------------------------
struct Color
{
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    constexpr Color() = default;
    constexpr Color(std::uint8_t red, std::uint8_t green, std::uint8_t blue, std::uint8_t alpha = 255)
        : r(red), g(green), b(blue), a(alpha) {}

    friend constexpr bool operator==(const Color &, const Color &) = default;

    static const Color Black;
    static const Color White;
    static const Color Red;
    static const Color Green;
    static const Color Blue;
    static const Color Yellow;
    static const Color Magenta;
    static const Color Transparent;
};

inline constexpr Color Color::Black{0, 0, 0};
inline constexpr Color Color::White{255, 255, 255};
inline constexpr Color Color::Red{255, 0, 0};
inline constexpr Color Color::Green{0, 255, 0};
inline constexpr Color Color::Blue{0, 0, 255};
inline constexpr Color Color::Yellow{255, 255, 0};
inline constexpr Color Color::Magenta{255, 0, 255};
inline constexpr Color Color::Transparent{0, 0, 0, 0};

} // namespace engine
