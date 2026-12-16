#pragma once

#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"
#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/Panel.h"
#include "pokemon_rpg/core/GameContext.h"

class InputManager;

// Context passed to pause menu action commands — only what Resume/Quit need
struct PauseActionContext
{
    StateMachine<IGameState> &stateMachine;
    InputManager &input;
};

// ---------------------------------------------------------------------------
// PauseState — sits on top of GameplayState. Doesn't touch
// GameSession at all; BlocksUpdateBelow (default true) freezes
// gameplay logic, BlocksRenderBelow=false lets the frozen world still
// render behind whatever pause UI this draws.
// ---------------------------------------------------------------------------
class PauseState : public IGameState
{
public:
    PauseState(GameContext ctx,
               std::filesystem::path fontPath = {});

    void OnEnter() override;
    void OnExit() override;
    void Update(const FrameTime &frameTime) override;
    void Render(RenderSystem &renderSystem, const FrameTime &frameTime) override;

private:
    static constexpr float kBoxWidth = 600.f;
    static constexpr float kBoxHeight = 120.f;

    GameContext ctx_;

    KeyBindings<MenuContext> navInput_;
    Panel<PauseActionContext> panel_;

    std::filesystem::path fontPath_;
    FontHandle font_; // from ctx_.engine.resources at first Render
};