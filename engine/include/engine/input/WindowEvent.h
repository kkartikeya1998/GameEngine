#pragma once

#include <utility>
#include <variant>

#include "engine/input/Key.h"
#include "engine/input/MouseButton.h"
#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// WindowEvent — a platform window event in engine terms (D35). The backend
// that owns the window (SFMLRenderer) translates its events to these;
// Application pumps them into InputManager every frame. Events the engine
// doesn't use are dropped by the backend.
// ---------------------------------------------------------------------------
struct WindowEvent
{
    struct Closed {};
    struct FocusLost {};
    struct FocusGained {};
    struct KeyPressed { Key key = Key::Unknown; };
    struct KeyReleased { Key key = Key::Unknown; };
    struct MousePressed { MouseButton button = MouseButton::Unknown; };
    struct MouseReleased { MouseButton button = MouseButton::Unknown; };
    struct MouseMoved { Vec2i position; };  // window pixels, top-left origin
    struct Resized { Vec2u size; };         // new window size in pixels

    using Data = std::variant<Closed, FocusLost, FocusGained, KeyPressed, KeyReleased, MousePressed,
                              MouseReleased, MouseMoved, Resized>;

    Data data;

    template <typename T>
    WindowEvent(T event) : data(std::move(event)) {}

    template <typename T>
    bool is() const { return std::holds_alternative<T>(data); }

    template <typename T>
    const T *getIf() const { return std::get_if<T>(&data); }
};

} // namespace engine
