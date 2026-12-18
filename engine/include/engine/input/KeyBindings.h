#pragma once

#include <memory>
#include <variant>
#include <vector>
#include "engine/input/InputManager.h"
#include "engine/input/ICommand.h"

namespace engine
{
enum class TriggerMode { Hold, Press };

// What a binding listens to: a key or a mouse button.
using InputSource = std::variant<Key, MouseButton>;

// Owned by a single state. Rebinding controls = calling bind() again,
// e.g. loading a saved keymap profile — the state's update() logic
// never changes.
template <typename Context>
class KeyBindings {
public:
    void bind(InputSource source, std::shared_ptr<ICommand<Context>> command, TriggerMode mode = TriggerMode::Hold)
    {
        for (auto& b : bindings_) {
            if (b.source == source) { b.command = std::move(command); b.mode = mode; return; }
        }
        bindings_.push_back({source, std::move(command), mode});
    }

    Context poll(const InputManager& input) const
    {
        Context ctx{};
        for (const auto& b : bindings_) {
            if (isTriggered(input, b))
                b.command->execute(ctx);
        }
        return ctx;
    }

private:
    struct Binding {
        InputSource source;
        std::shared_ptr<ICommand<Context>> command;
        TriggerMode mode;
    };

    static bool isTriggered(const InputManager& input, const Binding& b)
    {
        const bool hold = b.mode == TriggerMode::Hold;
        if (const Key* key = std::get_if<Key>(&b.source))
            return hold ? input.isKeyDown(*key) : input.wasKeyPressed(*key);
        const MouseButton button = std::get<MouseButton>(b.source);
        return hold ? input.isButtonDown(button) : input.wasButtonPressed(button);
    }

    std::vector<Binding> bindings_;
    // Bindings execute in insertion order; for fields that a later command
    // can overwrite (the move direction), the last matching bound key wins
    // if two opposing keys are held simultaneously.
};

} // namespace engine
