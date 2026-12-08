#include "game/state/PauseState.h"
#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "engine/input/InputManager.h"
#include "game/core/ContentManifest.h"
#include "game/ui/UISystem.h"
#include "game/state/MenuInput.h"

// Resumes gameplay by popping this state — OnResume() fires on GameplayState below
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
    const sf::Vector2f viewport = renderSystem.viewportSize();
    renderSystem.submitRect(
        RenderLayer::ScreenOverlay, 0.f,
        0.f, 0.f,
        viewport.x,
        viewport.y,
        sf::Color(0, 0, 0, 150),
        /*screenSpace=*/true); // fullscreen dim, drawn beneath the panel

    // 70% of the way down the free space, as before S05 (then computed from
    // the compile-time resolution).
    panel_.layout.offset.y = (viewport.y - kBoxHeight) * 0.7f;

    // Fetched at first render: the cache loads the font once and owns it, so
    // the queued text can borrow it until endFrame.
    if (!font_.valid())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
    UISystem::Render(panel_, renderSystem, ctx_.engine.resources.get(font_)); // panel backdrop + options, replaces old hardcoded box/text
}