#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/Registry.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/render/Color.h"
#include "engine/state/StateMachine.h"

#include "pokemon_rpg/state/GameplayState.h"
#include "pokemon_rpg/content/metadata/Species.h"
#include "pokemon_rpg/core/ContentManifest.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/ecs/battle/CreatureComponent.h"
#include "pokemon_rpg/ecs/battle/CreatureRecord.h"
#include "pokemon_rpg/events/BattleEvents.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/session/SceneLibrary.h"
#include "pokemon_rpg/session/SessionContent.h"
#include "pokemon_rpg/state/GameplayBindings.h"
#include "pokemon_rpg/state/StateFactory.h"

#include "engine/logging/Logger.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::Color;
using engine::EntityID;
using engine::FrameTime;
using engine::IGameState;
using engine::PositionComponent;
using engine::Registry;
using engine::RenderSystem;

namespace
{
#ifdef ENGINE_DEBUG
    // F8 puts these in the player's slots 1-4.
    constexpr std::string_view kDebugMoves[] = {"ember", "whirlpool", "lava_plume", "flamethrower"};

    // F5 goes to the next scene by id, after the last to the first.
    std::string nextDebugScene(const SceneLibrary &scenes, const std::string &current)
    {
        std::string first;
        std::string next;
        scenes.forEach([&](const Scene &scene)
        {
            if (first.empty())
                first = scene.id;
            if (next.empty() && scene.id > current)
                next = scene.id;
        });
        return next.empty() ? first : next;
    }
#endif
}

GameplayState::GameplayState(GameContext ctx)
    : GameplayState(ctx, ctx.content.uiFont)
{
}

GameplayState::~GameplayState() = default;

GameplayState::GameplayState(GameContext ctx,
                             std::filesystem::path fontPath)
    : ctx_(ctx),
      fontPath_(std::move(fontPath)),
      debug_(GameplayBindings::makeDebug()),
      renderer_(ctx.engine.resources, ctx.engine.assets, ctx.config),
      shake_(ctx.config.cameraShake),
      presenter_(uiContextOf(ctx), ctx.config.evolution)
{
    LOG_INFO("Creating state");
}

void GameplayState::onEnter()
{
    LOG_INFO("Entering State");
    // The session starts on entering gameplay, not at app boot. Its constructor
    // enters the scene and spawns the player and camera.
    session_ = std::make_unique<GameSession>(
        SessionDeps{ctx_.engine.assets, ctx_.events, ctx_.config, ctx_.random, presenter_, presenter_,
                    ctx_.sessionContent},
        ctx_.content.startScene);

    // Damage numbers, exp and items got: facts shown as popups over the session.
    popups_.emplace(ctx_.events, *session_, ctx_.engine.assets, ctx_.config.battle.healthBar);
    // The level up of the player: a notice beside the HUD's exp bar.
    levelUp_.emplace(ctx_.events, *session_);
    // A blow to the player shakes the picture, by the share of health it took (D191).
    subs_.add(ctx_.events.subscribe<CombatantDamaged>([this](const CombatantDamaged &hit)
    {
        if (hit.target == session_->player() && hit.hpMax > 0)
            shake_.hit(static_cast<float>(hit.hpLost) / static_cast<float>(hit.hpMax));
    }));

    // The cache owns the font (loaded once per process); popups submit its handle.
    if (!fontPath_.empty())
        font_ = ctx_.engine.resources.font(fontPath_.generic_string());

    // Entered in this same update, so it has the controls from the first frame on.
    auto exploration = StateFactory::makeExploration(ctx_, *session_);
    control_ = exploration.get();
    battleControls_ = false;
    ctx_.engine.states.push(std::move(exploration));
}

void GameplayState::onExit()
{
    LOG_INFO("Exiting state");
    control_ = nullptr; // it was above this one, so it is gone already
    subs_.clear();
    levelUp_.reset(); // before the session they hold
    popups_.reset();
    session_.reset();
}

void GameplayState::update(const FrameTime &frameTime)
{
    LOG_TRACE("Updating State");
    if (!session_)
        return;

    // The state in control is above, so it was updated first and has steered the player.
    // If a battle began since the last tick (E, a dialogue's end), or ended since (a map
    // change), it was still the old one, and is replaced at the end of this update.
    followMode();

#ifdef ENGINE_DEBUG
    const GameplayIntent debug = debug_.poll(ctx_.engine.input);
    if (debug.cycleDebugMap)
        // applied at the end of this tick
        session_->requestMapChange(nextDebugScene(ctx_.sessionContent.scenes, session_->sceneId()));
    if (debug.debugLevelUp)
    {
        ProgressionService &progression = session_->progression();
        (void)progression.grant(session_->player(), progression.toNextLevel(session_->player())); // 0 at level 100
    }
    if (debug.debugTeachMoves)
        session_->teachPlayer(kDebugMoves);
    if (debug.debugAddPokemon)
        addDebugPokemon();
    if (debug.debugNextLeader)
        nextDebugLeader();
#endif

    levelUp_->update(static_cast<float>(frameTime.dt));
    shake_.update(static_cast<float>(frameTime.dt));
    session_->tick(frameTime);
    followMode(); // a battle that the tick began or ended
}

void GameplayState::addDebugPokemon()
{
    const auto &forms = ctx_.sessionContent.forms;
    const EntityID player = session_->player();
    const Registry &registry = std::as_const(*session_).world().registry();
    const auto *leader = registry.get<CreatureComponent>(player);
    const auto *at = registry.get<PositionComponent>(player);
    if (forms.empty() || !leader || !at)
        return;
    auto next = forms.upper_bound(lastDebugSpecies_);
    if (next == forms.end())
        next = forms.begin();

    PartyService &party = session_->party();
    if (party.isFull(player) && party.release(player, 0) && nextDebugLeader_ > 0)
        --nextDebugLeader_; // the others moved up
    const AssetDatabase &assets = ctx_.engine.assets;
    const auto species = assets.handle<Species>(next->first);
    if (!party.add(player, CreatureRecord::make(assets, species, leader->level)))
        return;
    lastDebugSpecies_ = next->first;
    session_->popUp(player, {at->x, at->y},
                    std::format("+ {} ({}/{})", assets.get(species).name, party.size(player), PartyService::kMaxSize),
                    Color{255, 255, 255, 255});
}

void GameplayState::nextDebugLeader()
{
    const std::size_t waiting = session_->party().others(session_->player()).size();
    if (waiting == 0)
        return;
    // The old leader waits in the new one's place, so counting on through the places
    // has each lead in turn.
    const std::size_t index = nextDebugLeader_ % waiting;
    if (session_->changeLeader(index))
        nextDebugLeader_ = index + 1;
}

void GameplayState::followMode()
{
    const bool running = session_->battles().isRunning();
    if (running == battleControls_)
        return;
    auto next = running ? StateFactory::makeBattle(ctx_, *session_, font_)
                        : StateFactory::makeExploration(ctx_, *session_);
    const IGameState *const previous = std::exchange(control_, next.get());
    battleControls_ = running;
    // Where the old one stands, not on top: the tick that ended a battle may have
    // pushed a dialogue, which stays above.
    ctx_.engine.states.replace(previous, std::move(next));
}

void GameplayState::updateBlocked(const FrameTime &frameTime, bool stilled)
{
    shake_.update(static_cast<float>(frameTime.dt));
    if (session_ && !stilled)
        session_->tickUnderOverlay(frameTime);
}

void GameplayState::render(RenderSystem &renderSystem, const FrameTime &)
{
    if (!session_)
        return;

    const auto levelUp = levelUp_ ? levelUp_->shown() : std::nullopt;
    renderer_.render(renderSystem, *session_, font_, levelUp, shake_.offset());
}

} // namespace pokemon_rpg
