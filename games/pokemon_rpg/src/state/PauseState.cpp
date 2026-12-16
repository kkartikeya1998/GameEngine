#include "pokemon_rpg/state/PauseState.h"
#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "engine/input/InputManager.h"
#include "pokemon_rpg/core/ContentManifest.h"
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
        ctx.stateMachine.Pop();
    }
};

// Requests application quit via InputManager
class QuitCommand : public ICommand<PauseActionContext>
{
public:
    void execute(PauseActionContext &ctx) const override
    {
        ctx.input.RequestQuit();
    }
};

void PauseState::OnEnter()
{
    LOG_INFO("Entering state");
}

void PauseState::OnExit()
{
    LOG_INFO("Exiting state");
}

PauseState::PauseState(GameContext ctx,
                       std::filesystem::path fontPath)
    : ctx_(ctx)
{
    LOG_INFO("Creating state");
    fontPath_ = fontPath.empty() ? ctx.content.uiFont : std::move(fontPath);

    MenuInput::BindDefaults(navInput_);
    MenuInput::BindBackKey(navInput_, Key::Escape);

    panel_.type = UIType::NonDiegetic; // pause menu is pure UI, not in-world
    panel_.layout = {
        HorizontalAnchor::Center,
        VerticalAnchor::Top, // Top + offset: the y offset is set from the viewport in Render
        {.mode = UISizeMode::Fixed, .value = {kBoxWidth, kBoxHeight}},
        {.x = 0.f, .y = 0.f}};
    panel_.options.push_back({"Continue", std::make_shared<ResumeCommand>()}); // index 0, default selection
    panel_.options.push_back({"Quit", std::make_shared<QuitCommand>()});       // index 1
}

void PauseState::Update(const FrameTime &)
{
    LOG_TRACE("Updating state");

    MenuContext nav = navInput_.poll(ctx_.engine.input); // translate raw keys to menu intent

    if (UISystem::HandleDefaultBack(nav, ctx_.engine.states))
        return; // Escape already popped — don't also run navigation this frame

    PauseActionContext actionCtx{ctx_.engine.states, ctx_.engine.input}; // what Resume/Quit commands need
    UISystem::HandleNavigation(panel_, nav, actionCtx);              // move cursor / fire selected command
}

void PauseState::Render(RenderSystem &renderSystem, const FrameTime &)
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

    // Fetched at first render (tests that never render load nothing); the
    // cache loads the font once and owns it.
    if (!font_.valid())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
    UISystem::Render(panel_, renderSystem, font_); // panel backdrop + options
}

} // namespace pokemon_rpg
