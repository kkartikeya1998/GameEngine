#pragma once
#include <functional>
#include <memory>
#include <string>
#include "engine/state/IGameState.h"
#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/DialogueBoxData.h"
#include "pokemon_rpg/state/UiContext.h"

namespace engine { class InputManager; }

namespace pokemon_rpg
{

class DialogueState : public engine::IGameState
{
public:
    // onDone runs once, when the dialogue is confirmed or dismissed (may be empty).
    DialogueState(UiContext ui, std::string text, std::function<void()> onDone = {});
    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;
    bool blocksRenderBelow() const override { return false; }

    // What confirm and cancel do: pop this state (applied at the end of the
    // stack's update), then run onDone. Later calls do nothing.
    void finish();

    const std::string &text() const { return text_; }

private:
    UiContext ui_;
    engine::KeyBindings<MenuContext> navInput_;
    DialogueBoxData box_;
    std::string text_;
    std::function<void()> onDone_;
    bool finished_ = false;
};

} // namespace pokemon_rpg
