#pragma once

#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"
#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/Panel.h"
#include "pokemon_rpg/state/UiContext.h"

namespace engine { class InputManager; }

namespace pokemon_rpg
{

// Context passed to pause menu action commands — only what Resume/Quit need
struct PauseActionContext
{
    engine::StateMachine<engine::IGameState> &stateMachine;
    engine::InputManager &input;
};

// ---------------------------------------------------------------------------
// PauseState — sits on top of ExplorationState, or of BattleState. Doesn't touch
// GameSession at all; blocksUpdateBelow (default true) freezes
// gameplay logic, stillsBelow its effects and popups too (D199), and
// blocksRenderBelow=false lets the frozen world still render behind
// whatever pause UI this draws.
// ---------------------------------------------------------------------------
class PauseState : public engine::IGameState
{
public:
    explicit PauseState(UiContext ui);

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;
    bool stillsBelow() const override { return true; }

private:
    static constexpr float kBoxWidth = 600.f;
    static constexpr float kBoxHeight = 120.f;

    UiContext ui_;

    engine::KeyBindings<MenuContext> navInput_;
    Panel<PauseActionContext> panel_;
};

} // namespace pokemon_rpg
