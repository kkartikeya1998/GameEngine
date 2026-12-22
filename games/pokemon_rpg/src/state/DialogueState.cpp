#include "pokemon_rpg/state/DialogueState.h"
#include "engine/input/InputManager.h"
#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "pokemon_rpg/ui/UISystem.h"
#include "pokemon_rpg/state/MenuInput.h"

namespace pokemon_rpg
{
using engine::FrameTime;
using engine::Key;
using engine::MouseButton;
using engine::RenderSystem;
using engine::TriggerMode;

void DialogueState::onEnter()
{
    LOG_INFO("Entering state: " + text_);
}

void DialogueState::onExit()
{
    LOG_INFO("Exiting state");
}

DialogueState::DialogueState(UiContext ui, std::string text, std::function<void()> onDone)
    : ui_(ui), text_(std::move(text)), onDone_(std::move(onDone))
{
    LOG_INFO("Creating state");

    navInput_.bind(Key::Enter, std::make_shared<ConfirmCommand>(), TriggerMode::Press);
    navInput_.bind(Key::E, std::make_shared<ConfirmCommand>(), TriggerMode::Press);
    navInput_.bind(MouseButton::Left, std::make_shared<ConfirmCommand>(), TriggerMode::Press);
    MenuInput::bindBackKey(navInput_, Key::Escape);

    box_.text = text_;
    box_.layout = {
        HorizontalAnchor::Center,
        VerticalAnchor::Bottom,
        {.mode = UISizeMode::Fixed, .value = {600.f, 150.f}},
        {.x = 0.f, .y = -20.f} // 20px margin from the bottom edge
    };
}

void DialogueState::update(const FrameTime &)
{
    LOG_TRACE("Updating state");
    MenuContext nav = navInput_.poll(ui_.input);

    if (nav.confirm || nav.cancel)
        finish();
}

void DialogueState::finish()
{
    if (finished_)
        return;
    finished_ = true;
    ui_.states.pop();
    // May push the script's next dialogue: applied after the pop, in this
    // same Update, so it shows without a gap frame.
    if (onDone_)
        onDone_();
}

void DialogueState::render(RenderSystem &renderSystem, const FrameTime &)
{
    LOG_TRACE("Rendering state");
    UISystem::render(box_, renderSystem, ui_.font());
}

} // namespace pokemon_rpg
