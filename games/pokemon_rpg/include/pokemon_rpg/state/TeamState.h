#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/input/KeyBindings.h"
#include "engine/state/IGameState.h"
#include "engine/utility/Result.h"
#include "pokemon_rpg/domain/party/PartyService.h"
#include "pokemon_rpg/state/UiContext.h"
#include "pokemon_rpg/ui/MenuCommands.h"
#include "pokemon_rpg/ui/Panel.h"

namespace engine { class AssetDatabase; }

namespace pokemon_rpg
{
struct GameConfig;
struct SessionContent;

// ---------------------------------------------------------------------------
// TeamState — the player's team (wild_pokemon WP11, D215, D230), on T outside a
// battle: picture, name, level and HP of each, the one that leads first. Up and
// Down choose one and Enter opens what can be done with it: make it the leader,
// change its place among those who wait, or release it, which asks first. Escape
// or T goes one step back, and from the list closes the screen.
//
// It opens in a jump or while the player is hurt too: then only the leader can't
// be changed, and a line says why.
// ---------------------------------------------------------------------------
class TeamState : public engine::IGameState
{
public:
    // GameSession::changeLeader.
    using ChangeLeaderFn = std::function<engine::Result<void, LeadError>(std::size_t index)>;

    enum class Mode
    {
        Team,      // choosing a Pokemon
        Actions,   // choosing what to do with it
        Moving,    // Up and Down move it
        Releasing, // asked whether it shall go
    };

    // `party` and what `changeLeader` calls belong to the session of the
    // GameplayState below this overlay on the stack, which outlives it. `player` stays
    // the same meanwhile, as no map change happens under an overlay. The rest
    // is the engine's and PokemonGame's, which outlive every state.
    TeamState(UiContext ui, const engine::AssetDatabase &assets, const GameConfig &config,
              const SessionContent &content, PartyService &party, engine::EntityID player,
              ChangeLeaderFn changeLeader);

    void onEnter() override;
    void onExit() override;
    void update(const engine::FrameTime &frameTime) override;
    void render(engine::RenderSystem &renderSystem, const engine::FrameTime &frameTime) override;
    // As the other menus (D199).
    bool stillsBelow() const override { return true; }

    Mode mode() const { return mode_; }
    // The chosen Pokemon: 0 leads, n is the (n-1)th of those who wait.
    std::size_t selected() const { return selected_; }
    // The line at the bottom: what was done or why not, a question, or the keys.
    std::string line() const;

private:
    enum class Action
    {
        Lead,
        Move,
        Release,
        Back,
        Keep, // "No" to the question
        LetGo,
    };
    struct NoAction
    {
    }; // the options carry no command: actions_ says what each does

    void handleTeam(const MenuContext &nav);
    void handleOptions(const MenuContext &nav);
    void handleMoving(const MenuContext &nav);
    void openActions();
    void askRelease();
    void run(Action action);
    // The chosen one, who waits, goes to place `to` (as selected()).
    void moveTo(std::size_t to);
    void addOption(std::string label, Action action);
    std::string nameOf(std::size_t member) const;

    UiContext ui_;
    const engine::AssetDatabase &assets_;
    const GameConfig &config_;
    const SessionContent &content_; // the forms, for the pictures
    PartyService &party_;
    engine::EntityID player_;
    ChangeLeaderFn changeLeader_;

    engine::KeyBindings<MenuContext> navInput_;
    Mode mode_ = Mode::Team;
    std::size_t selected_ = 0;
    std::size_t movedFrom_ = 0;    // where the one being moved was, for Escape
    std::string message_;          // until the next key
    Panel<NoAction> options_;      // beside the team, in Actions and Releasing
    std::vector<Action> actions_;  // one for each option
};

} // namespace pokemon_rpg
