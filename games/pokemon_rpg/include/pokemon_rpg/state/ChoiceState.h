#pragma once
#include <cstddef>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>
#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/ui/DialogueBoxData.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/Panel.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// ChoiceState — a question in the dialogue box, with its options in a small
// list above the box's right end (a "choice" step, D46). Up and Down move the
// cursor and wrap; E or Enter picks; Escape picks the last option. Freezes the
// gameplay below, as a dialogue does, and lets it render.
// ---------------------------------------------------------------------------
class ChoiceState : public engine::IGameState
{
public:
    // onChosen runs once, with the index of the picked label. `labels` must
    // not be empty.
    ChoiceState(GameContext ctx, std::string text, std::vector<std::string> labels,
                std::function<void(std::size_t)> onChosen, std::filesystem::path fontPath = {});

    void OnEnter() override;
    void OnExit() override;
    void Update(const engine::FrameTime &frameTime) override;
    void Render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;
    bool BlocksRenderBelow() const override { return false; }

    // What one frame's menu input does (Update polls the keyboard for it).
    void handle(const MenuContext &nav);
    // Pops this state (applied at the end of the stack's Update), then runs
    // onChosen with `index`. Later calls do nothing.
    void choose(std::size_t index);

    std::size_t selected() const { return static_cast<std::size_t>(panel_.selectedIndex); }

private:
    struct NoAction
    {
    }; // the options carry no command: handle() decides what a confirm does

    GameContext ctx_;
    engine::KeyBindings<MenuContext> navInput_;
    DialogueBoxData box_;
    Panel<NoAction> panel_;
    std::filesystem::path fontPath_;
    engine::FontHandle font_; // from ctx_.engine.resources at first Render
    std::function<void(std::size_t)> onChosen_;
    bool chosen_ = false;
};

} // namespace pokemon_rpg
