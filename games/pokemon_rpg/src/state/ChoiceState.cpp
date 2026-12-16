#include "pokemon_rpg/state/ChoiceState.h"
#include <utility>
#include "engine/logging/Logger.h"
#include "engine/state/StateMachine.h"
#include "engine/utility/Assert.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/state/MenuInput.h"
#include "pokemon_rpg/ui/UISystem.h"

namespace pokemon_rpg
{
using engine::FrameTime;
using engine::Key;
using engine::RenderSystem;
using engine::TriggerMode;

namespace
{
    // Matches DialogueState's box: 600 x 150, 20 px above the bottom edge.
    constexpr float kBoxWidth = 600.f;
    constexpr float kBoxHeight = 150.f;
    constexpr float kBoxMargin = 20.f;
    // The option list: its padding and line height are UISystem's.
    constexpr float kListWidth = 180.f;
    constexpr float kListPadding = 20.f;
    constexpr float kLineHeight = 28.f;
    constexpr float kListGap = 8.f;
}

ChoiceState::ChoiceState(GameContext ctx, std::string text, std::vector<std::string> labels,
                         std::function<void(std::size_t)> onChosen, std::filesystem::path fontPath)
    : ctx_(ctx), onChosen_(std::move(onChosen))
{
    ENGINE_ASSERT_MSG(!labels.empty(), "ChoiceState: a choice needs at least one option");
    fontPath_ = fontPath.empty() ? ctx.content.uiFont : std::move(fontPath);

    MenuInput::BindDefaults(navInput_);
    navInput_.bind(Key::E, std::make_shared<ConfirmCommand>(), TriggerMode::Press);

    box_.text = std::move(text);
    box_.layout = {HorizontalAnchor::Center,
                   VerticalAnchor::Bottom,
                   {.mode = UISizeMode::Fixed, .value = {kBoxWidth, kBoxHeight}},
                   {.x = 0.f, .y = -kBoxMargin}};

    for (std::string &label : labels)
        panel_.options.push_back({std::move(label), nullptr});
    const float listHeight = 2.f * kListPadding + kLineHeight * static_cast<float>(panel_.options.size());
    panel_.layout = {HorizontalAnchor::Center,
                     VerticalAnchor::Bottom,
                     {.mode = UISizeMode::Fixed, .value = {kListWidth, listHeight}},
                     // Right end on the box's right end, just above the box.
                     {.x = (kBoxWidth - kListWidth) / 2.f, .y = -(kBoxMargin + kBoxHeight + kListGap)}};
}

void ChoiceState::OnEnter()
{
    LOG_INFO("Entering state: " + box_.text);
}

void ChoiceState::OnExit()
{
    LOG_INFO("Exiting state");
}

void ChoiceState::Update(const FrameTime &)
{
    handle(navInput_.poll(ctx_.engine.input));
}

void ChoiceState::handle(const MenuContext &nav)
{
    const int count = static_cast<int>(panel_.options.size());
    if (nav.navigateDown)
        panel_.selectedIndex = (panel_.selectedIndex + 1) % count;
    if (nav.navigateUp)
        panel_.selectedIndex = (panel_.selectedIndex - 1 + count) % count;
    if (nav.confirm)
        choose(selected());
    else if (nav.cancel)
        choose(panel_.options.size() - 1);
}

void ChoiceState::choose(std::size_t index)
{
    if (chosen_)
        return;
    chosen_ = true;
    ctx_.engine.states.Pop();
    // May push the branch's first dialogue: applied after the pop, in this
    // same Update, so it shows without a gap frame.
    if (onChosen_)
        onChosen_(index);
}

void ChoiceState::Render(RenderSystem &renderSystem, const FrameTime &)
{
    // Fetched at first render (tests that never render load nothing).
    if (!font_.valid())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());
    UISystem::Render(box_, renderSystem, font_);
    UISystem::Render(panel_, renderSystem, font_);
}

} // namespace pokemon_rpg
