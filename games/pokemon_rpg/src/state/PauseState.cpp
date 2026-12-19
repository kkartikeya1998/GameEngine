#include "pokemon_rpg/state/PauseState.h"
#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "engine/input/InputManager.h"
#include "pokemon_rpg/ui/UISystem.h"
#include "pokemon_rpg/state/MenuInput.h"

namespace pokemon_rpg
{
using engine::Color;
using engine::FrameTime;
using engine::ICommand;
using engine::Key;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

// Resumes gameplay by popping this state; GameplayState below updates again next frame
class ResumeCommand : public ICommand<PauseActionContext>
{
public:
    void execute(PauseActionContext &ctx) const override
    {
        ctx.stateMachine.pop();
    }
};

// Requests application quit via InputManager
class QuitCommand : public ICommand<PauseActionContext>
{
public:
    void execute(PauseActionContext &ctx) const override
    {
        ctx.input.requestQuit();
    }
};

void PauseState::onEnter()
{
    LOG_INFO("Entering state");
}

void PauseState::onExit()
{
    LOG_INFO("Exiting state");
}

PauseState::PauseState(UiContext ui)
    : ui_(ui)
{
    LOG_INFO("Creating state");
    MenuInput::bindDefaults(navInput_);
    MenuInput::bindBackKey(navInput_, Key::Escape);

    panel_.type = UIType::NonDiegetic; // pause menu is pure UI, not in-world
    panel_.layout = {
        HorizontalAnchor::Center,
        VerticalAnchor::Top, // Top + offset: the y offset is set from the viewport in Render
        {.mode = UISizeMode::Fixed, .value = {kBoxWidth, kBoxHeight}},
        {.x = 0.f, .y = 0.f}};
    panel_.options.push_back({"Continue", std::make_shared<ResumeCommand>()}); // index 0, default selection
    panel_.options.push_back({"Quit", std::make_shared<QuitCommand>()});       // index 1
}

void PauseState::update(const FrameTime &)
{
    LOG_TRACE("Updating state");

    MenuContext nav = navInput_.poll(ui_.input); // translate raw keys to menu intent

    if (UISystem::handleDefaultBack(nav, ui_.states))
        return; // Escape already popped — don't also run navigation this frame

    PauseActionContext actionCtx{ui_.states, ui_.input}; // what Resume/Quit commands need
    UISystem::handleNavigation(panel_, nav, actionCtx);              // move cursor / fire selected command
}

void PauseState::render(RenderSystem &renderSystem, const FrameTime &)
{
    LOG_TRACE("Rendering state");
    const Vec2f viewport = renderSystem.viewportSize();
    renderSystem.submitRect(
        RenderLayer::ScreenOverlay, 0.f,
        0.f, 0.f,
        viewport.x,
        viewport.y,
        Color(0, 0, 0, 150),
        /*screenSpace=*/true); // fullscreen dim, drawn beneath the panel

    // 70% of the way down the space the panel leaves free.
    panel_.layout.offset.y = (viewport.y - kBoxHeight) * 0.7f;

    UISystem::render(panel_, renderSystem, ui_.font()); // panel backdrop + options
}

} // namespace pokemon_rpg
