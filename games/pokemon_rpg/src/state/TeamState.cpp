#include "pokemon_rpg/state/TeamState.h"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/input/InputManager.h"
#include "engine/logging/Logger.h"
#include "engine/render/RenderLayer.h"
#include "engine/render/RenderSystem.h"
#include "engine/state/StateMachine.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/ecs/battle/HealthBarSystem.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/state/HudBar.h"
#include "pokemon_rpg/state/MenuInput.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"
#include "pokemon_rpg/state/SpeciesPicture.h"
#include "pokemon_rpg/ui/TextWrap.h"
#include "pokemon_rpg/ui/UILayoutResolver.h"
#include "pokemon_rpg/ui/UISystem.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::Color;
using engine::EntityID;
using engine::FontHandle;
using engine::FrameTime;
using engine::Key;
using engine::RenderAnchor;
using engine::RenderLayer;
using engine::RenderSystem;
using engine::Vec2f;

namespace
{
    // Screen px. Six rows, the title and the line fit into the 576 of the view.
    constexpr float kWidth = 440.f;
    constexpr float kPadding = 16.f;
    constexpr float kTitleHeight = 36.f;
    constexpr float kRowHeight = 64.f;
    constexpr float kLineHeight = 22.f;
    constexpr float kFooterHeight = 2.f * kLineHeight + 8.f;
    constexpr float kHeight = 2.f * kPadding + kTitleHeight +
                              static_cast<float>(PartyService::kMaxSize) * kRowHeight + kFooterHeight;
    // In a row, from its left and top.
    constexpr float kPictureMiddle = 44.f;
    constexpr float kFeet = 58.f;
    constexpr float kPictureHeight = 54.f;
    constexpr float kTextLeft = 92.f;
    constexpr float kNameTop = 10.f;
    constexpr float kBarTop = 42.f;
    constexpr float kHpTop = 34.f;
    constexpr float kHpGap = 12.f;
    constexpr Vec2f kBarSize{180.f, 6.f};

    constexpr unsigned int kTitleSize = 24;
    constexpr unsigned int kNameSize = 20;
    constexpr unsigned int kSmallSize = 18;

    // The options, right of the team; their padding and line height are UISystem's.
    constexpr float kOptionsWidth = 200.f;
    constexpr float kOptionsPadding = 20.f;
    constexpr float kOptionsLine = 28.f;
    constexpr float kOptionsGap = 8.f;

    // Above the HUD, which is at z 0. The options are UISystem's, at the same two.
    constexpr RenderLayer kLayer = RenderLayer::ScreenOverlay;
    constexpr float kBackZ = 1.f;
    constexpr float kFrontZ = 2.f;

    const char *whyNot(LeadError error)
    {
        switch (error)
        {
        case LeadError::NobodyThere:
            return "It isn't in the team any more.";
        case LeadError::Evolving:
            return "Not now: your Pokemon is evolving.";
        case LeadError::UsingMove:
            return "Not now: your Pokemon is using a move.";
        case LeadError::Hurt:
            return "Not now: your Pokemon was just hit.";
        case LeadError::Airborne:
            return "Not now: your Pokemon is in the air.";
        case LeadError::InBattle:
            return "Not in a battle.";
        case LeadError::InScript:
            return "Not now: something is going on.";
        }
        return "Not now.";
    }

    // `at` one down or up of `count` (> 0), wrapping.
    std::size_t stepped(std::size_t at, std::size_t count, const MenuContext &nav)
    {
        if (nav.navigateDown)
            at = (at + 1) % count;
        if (nav.navigateUp)
            at = (at + count - 1) % count;
        return at;
    }
}

TeamState::TeamState(UiContext ui, const AssetDatabase &assets, const GameConfig &config,
                     const SessionContent &content, PartyService &party, EntityID player, ChangeLeaderFn changeLeader)
    : ui_(ui), assets_(assets), config_(config), content_(content), party_(party), player_(player),
      changeLeader_(std::move(changeLeader))
{
    LOG_INFO("Creating state");
    MenuInput::bindDefaults(navInput_);
    MenuInput::bindBackKey(navInput_, Key::T);
}

void TeamState::onEnter()
{
    LOG_INFO("Entering state");
}

void TeamState::onExit()
{
    LOG_INFO("Exiting state");
}

void TeamState::update(const FrameTime &)
{
    LOG_TRACE("Updating state");
    const MenuContext nav = navInput_.poll(ui_.input);
    if (!nav.navigateUp && !nav.navigateDown && !nav.confirm && !nav.cancel)
        return;
    message_.clear();
    switch (mode_)
    {
    case Mode::Team:
        handleTeam(nav);
        break;
    case Mode::Actions:
    case Mode::Releasing:
        handleOptions(nav);
        break;
    case Mode::Moving:
        handleMoving(nav);
        break;
    }
}

void TeamState::handleTeam(const MenuContext &nav)
{
    if (UISystem::handleDefaultBack(nav, ui_.states))
        return;
    selected_ = stepped(selected_, party_.size(player_), nav);
    if (!nav.confirm)
        return;
    if (selected_ == 0)
        message_ = std::format("{} leads the team.", nameOf(0)); // and can't be moved or released
    else
        openActions();
}

void TeamState::handleOptions(const MenuContext &nav)
{
    if (nav.cancel)
    {
        run(mode_ == Mode::Releasing ? Action::Keep : Action::Back);
        return;
    }
    const std::size_t option = stepped(static_cast<std::size_t>(options_.selectedIndex), actions_.size(), nav);
    options_.selectedIndex = static_cast<int>(option);
    if (nav.confirm)
        run(actions_[option]);
}

void TeamState::handleMoving(const MenuContext &nav)
{
    if (nav.cancel)
    {
        moveTo(movedFrom_);
        mode_ = Mode::Team;
        return;
    }
    // Not past the ends, and not into the leader's place.
    if (nav.navigateUp && selected_ > 1)
        moveTo(selected_ - 1);
    if (nav.navigateDown && selected_ + 1 < party_.size(player_))
        moveTo(selected_ + 1);
    if (nav.confirm)
        mode_ = Mode::Team;
}

void TeamState::moveTo(std::size_t to)
{
    if (party_.move(player_, selected_ - 1, to - 1))
        selected_ = to;
}

void TeamState::openActions()
{
    mode_ = Mode::Actions;
    options_ = {};
    actions_.clear();
    addOption("Make leader", Action::Lead);
    if (party_.others(player_).size() > 1)
        addOption("Move", Action::Move);
    addOption("Release", Action::Release);
    addOption("Back", Action::Back);
}

void TeamState::askRelease()
{
    mode_ = Mode::Releasing;
    options_ = {};
    actions_.clear();
    addOption("No", Action::Keep); // first, so that Enter twice releases nobody
    addOption("Yes", Action::LetGo);
}

void TeamState::addOption(std::string label, Action action)
{
    options_.options.push_back({std::move(label), nullptr});
    actions_.push_back(action);
}

void TeamState::run(Action action)
{
    switch (action)
    {
    case Action::Lead:
        if (const auto led = changeLeader_(selected_ - 1); !led)
        {
            message_ = whyNot(led.error());
            return; // the options stay
        }
        selected_ = 0;
        mode_ = Mode::Team;
        message_ = std::format("{} leads the team now.", nameOf(0));
        return;
    case Action::Move:
        movedFrom_ = selected_;
        mode_ = Mode::Moving;
        return;
    case Action::Release:
        askRelease();
        return;
    case Action::Back:
        mode_ = Mode::Team;
        return;
    case Action::Keep:
        openActions();
        return;
    case Action::LetGo:
    {
        const std::string name = nameOf(selected_);
        if (party_.release(player_, selected_ - 1))
            message_ = std::format("{} was released. Bye, {}!", name, name);
        selected_ = std::min(selected_, party_.size(player_) - 1);
        mode_ = Mode::Team;
        return;
    }
    }
}

std::string TeamState::nameOf(std::size_t member) const
{
    const auto others = party_.others(player_);
    if (member > 0)
        return member <= others.size() ? assets_.get(others[member - 1].creature.species).name : std::string{};
    const std::optional<CreatureRecord> leader = party_.leader(player_);
    return leader ? assets_.get(leader->creature.species).name : std::string{};
}

std::string TeamState::line() const
{
    if (!message_.empty())
        return message_;
    switch (mode_)
    {
    case Mode::Team:
        return "Enter: choose, T: close";
    case Mode::Actions:
        return std::format("What about {}?", nameOf(selected_));
    case Mode::Moving:
        return "Up/Down: move, Enter: done";
    case Mode::Releasing:
        return std::format("Release {}? It won't come back.", nameOf(selected_));
    }
    return {};
}

void TeamState::render(RenderSystem &renderSystem, const FrameTime &)
{
    LOG_TRACE("Rendering state");
    const FontHandle font = ui_.font();
    const UIRect screen = UILayoutResolver::viewportBounds(renderSystem.viewportSize());
    const UIRect panel = UILayoutResolver::resolve({.size = {UISizeMode::Fixed, {kWidth, kHeight}}, .offset = {}}, screen);
    const auto text = [&](const std::string &what, float x, float y, unsigned int size, Color color)
    { renderSystem.submitText(kLayer, kFrontZ, font, what, x, y, size, color, /*screenSpace=*/true); };

    renderSystem.submitRect(kLayer, kBackZ, panel.x, panel.y, panel.width, panel.height, Color(0, 0, 0, 200), true);
    text(std::format("Team  {}/{}", party_.size(player_), PartyService::kMaxSize), panel.x + kPadding,
         panel.y + kPadding, kTitleSize, Color::White);

    const float rowsTop = panel.y + kPadding + kTitleHeight;
    const auto row = [&](std::size_t index, const CreatureRecord &member)
    {
        const float top = rowsTop + static_cast<float>(index) * kRowHeight;
        const bool chosen = index == selected_;
        if (chosen) // lighter while it is being moved
            renderSystem.submitRect(kLayer, kBackZ, panel.x, top, panel.width, kRowHeight,
                                    Color(255, 255, 255, mode_ == Mode::Moving ? 90 : 40), true);

        if (const auto picture = SpeciesPicture::of(content_, assets_, assets_.idOf(member.creature.species),
                                                    {panel.x + kPictureMiddle, top + kFeet}, kPictureHeight))
            renderSystem.submit(kLayer, kFrontZ, *picture, RenderAnchor::CenterBottom, /*screenSpace=*/true);

        const float left = panel.x + kTextLeft;
        const Color color = chosen ? Color::Yellow : Color::White;
        text(PlayerHudRenderer::label(assets_.get(member.creature.species).name, member.creature.level), left,
             top + kNameTop, kNameSize, color);
        const float hp = HealthBarSystem::targetOf(member.health);
        const PlayerHudConfig &look = config_.playerHud;
        const HudBar bar = HudBar::at({left, top + kBarTop}, kBarSize, look.border, hp);
        bar.submit(renderSystem, look.borderColor, look.background,
                   HealthBarRenderer::fillColor(hp, config_.battle.healthBar), kFrontZ);
        text(std::format("{}/{}", member.health.currentHP, member.health.maxHP),
             bar.border.position.x + bar.border.size.x + kHpGap, top + kHpTop, kSmallSize, color);
    };
    if (const std::optional<CreatureRecord> leader = party_.leader(player_))
        row(0, *leader);
    const auto others = party_.others(player_);
    for (std::size_t i = 0; i < others.size(); ++i)
        row(i + 1, others[i]);

    float lineTop = panel.y + panel.height - kPadding - 2.f * kLineHeight;
    for (const std::string &part : TextWrap::lines(line(), panel.width - 2.f * kPadding, [&](const std::string &piece)
                                                   { return renderSystem.textWidth(font, piece, kSmallSize); }))
    {
        text(part, panel.x + kPadding, lineTop, kSmallSize, Color::White);
        lineTop += kLineHeight;
    }

    if (mode_ != Mode::Actions && mode_ != Mode::Releasing)
        return;
    const float height = 2.f * kOptionsPadding + kOptionsLine * static_cast<float>(options_.options.size());
    // Its top at the chosen row's, but not below the team's end.
    const float top = std::min(rowsTop + static_cast<float>(selected_) * kRowHeight, panel.y + panel.height - height);
    options_.layout = {HorizontalAnchor::Left,
                       VerticalAnchor::Top,
                       {.mode = UISizeMode::Fixed, .value = {kOptionsWidth, height}},
                       {.x = panel.x + panel.width + kOptionsGap, .y = top}};
    UISystem::render(options_, renderSystem, font);
}

} // namespace pokemon_rpg
