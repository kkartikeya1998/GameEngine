#pragma once
#include <functional>
#include <memory>
#include <string>
#include "engine/state/IGameState.h"
#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/DialogueBoxData.h"
#include "pokemon_rpg/core/GameContext.h"

class InputManager;

class DialogueState : public IGameState
{
public:
    // onDone runs once, when the dialogue is confirmed or dismissed (may be empty).
    DialogueState(GameContext ctx, std::string text, std::function<void()> onDone = {},
                  std::filesystem::path fontPath = {});
    void OnEnter() override;
    void OnExit() override;
    void Update(const FrameTime &frameTime) override;
    void Render(RenderSystem &renderSystem, const FrameTime &frameTime) override;
    bool BlocksRenderBelow() const override { return false; }

    // What confirm and cancel do: pop this state (applied at the end of the
    // stack's Update), then run onDone. Later calls do nothing.
    void finish();

    const std::string &text() const { return text_; }

private:
    GameContext ctx_;
    KeyBindings<MenuContext> navInput_;
    DialogueBoxData box_;
    std::string text_;
    std::filesystem::path fontPath_;
    FontHandle font_; // from ctx_.engine.resources at first Render
    std::function<void()> onDone_;
    bool finished_ = false;
};