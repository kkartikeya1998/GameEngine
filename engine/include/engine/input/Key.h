#pragma once

#include <cstddef>
#include <cstdint>

namespace engine
{
// ---------------------------------------------------------------------------
// Key — the engine's keyboard keys (D35). A subset: letters, digits, arrows,
// the common control keys and F1–F12. The platform backend maps its own key
// codes to these; a key it can't map arrives as Unknown and is ignored by
// InputManager. Add a key here (before Count) and to the backend's mapping.
// ---------------------------------------------------------------------------
enum class Key : std::uint8_t
{
    Unknown = 0,

    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,

    Left, Right, Up, Down,

    Enter, Escape, Space, Tab, Backspace,
    LShift, RShift, LControl, RControl, LAlt, RAlt,

    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

    Count
};

inline constexpr std::size_t kKeyCount = static_cast<std::size_t>(Key::Count);

} // namespace engine
