#include "pokemon_rpg/state/DialogueState.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/ui/UISystem.h"
#include "pokemon_rpg/state/MenuInput.h"

namespace pokemon_rpg
{
using engine::FrameTime;
using engine::Key;
using engine::RenderSystem;
using engine::TriggerMode;

void DialogueState::OnEnter()
{
    LOG_INFO("Entering state: " + text_);
}

void DialogueState::OnExit()
{
    LOG_INFO("Exiting state");
}

DialogueState::DialogueState(GameContext ctx, std::string text, std::function<void()> onDone,
                             std::filesystem::path fontPath)
    : ctx_(ctx), text_(std::move(text)), onDone_(std::move(onDone))
{
    LOG_INFO("Creating state");
    fontPath_ = fontPath.empty() ? ctx.content.uiFont : std::move(fontPath);

    navInput_.bind(Key::Enter, std::make_shared<ConfirmCommand>(), TriggerMode::Press);
    navInput_.bind(Key::E, std::make_shared<ConfirmCommand>(), TriggerMode::Press);
    MenuInput::BindBackKey(navInput_, Key::Escape);

    box_.text = text_;
    box_.layout = {
        HorizontalAnchor::Center,
        VerticalAnchor::Bottom,
        {.mode = UISizeMode::Fixed, .value = {600.f, 150.f}},
        {.x = 0.f, .y = -20.f} // 20px margin from the bottom edge
    };
}

void DialogueState::Update(const FrameTime &)
{
    LOG_TRACE("Updating state");
    MenuContext nav = navInput_.poll(ctx_.engine.input);

    if (nav.confirm || nav.cancel)
        finish();
}

void DialogueState::finish()
{
    if (finished_)
        return;
    finished_ = true;
    ctx_.engine.states.Pop();
    // May push the script's next dialogue: applied after the pop, in this
    // same Update, so it shows without a gap frame.
    if (onDone_)
        onDone_();
}

void DialogueState::Render(RenderSystem &renderSystem, const FrameTime &)
{
    LOG_TRACE("Rendering state");
    // Fetched at first render (tests that never render load nothing); the
    // cache loads the font once and owns it.
    if (!font_.valid())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
    UISystem::Render(box_, renderSystem, font_);
}

} // namespace pokemon_rpg
