#pragma once

#include <cstddef>
#include <cstdint>

namespace engine
{
// The mouse buttons the engine knows. As Key: the backend maps its own codes to
// these, and a button it can't map arrives as Unknown and is ignored.
enum class MouseButton : std::uint8_t
{
    Unknown = 0,
    Left,
    Right,
    Middle,
    Count
};

inline constexpr std::size_t kMouseButtonCount = static_cast<std::size_t>(MouseButton::Count);

} // namespace engine
