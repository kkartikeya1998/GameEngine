#pragma once

#include "engine/state/IGameState.h"
#include "engine/state/StateMachine.h"
#include "engine/input/KeyBindings.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/Panel.h"
#include "pokemon_rpg/core/GameContext.h"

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
// PauseState — sits on top of GameplayState, or of BattleState. Doesn't touch
// GameSession at all; blocksUpdateBelow (default true) freezes
// gameplay logic, blocksRenderBelow=false lets the frozen world still
// render behind whatever pause UI this draws.
// ---------------------------------------------------------------------------
class PauseState : public engine::IGameState
{
public:
    PauseState(GameContext ctx,
               std::filesystem::path fontPath = {});

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;

private:
    static constexpr float kBoxWidth = 600.f;
    static constexpr float kBoxHeight = 120.f;

    GameContext ctx_;

    engine::KeyBindings<MenuContext> navInput_;
    Panel<PauseActionContext> panel_;

    std::filesystem::path fontPath_;
    engine::FontHandle font_; // from ctx_.engine.resources at first render
};

} // namespace pokemon_rpg
