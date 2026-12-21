#pragma once
#include <memory>
#include <vector>
#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"
#include "engine/events/SubscriptionSet.h"
#include "engine/utility/LifetimeToken.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class EvolutionService;
class HealthService;
class IEvolutionPresenter;
struct GameConfig;

// ---------------------------------------------------------------------------
// ProgressionService — the only code that changes a creature's exp and level
// (docs/06_exp_evo ARCHITECTURE §5.2, D65).
//
// It subscribes to OpponentDefeated: an opponent the player beat that was wild or
// in a led team (its leader too, D153) gives the player its yield (Experience::yield of its species' baseExp and its level,
// the event carries both) times GameConfig::experience.scale, at least 1,
// however the battle ends (D131). Any other opponent gives nothing.
//
// grant() adds exp and, while it reaches the next level (up to 100), raises the
// level: StatsComponent is recomputed from the species at the new level and
// the max HP set through HealthService (the damage taken is kept). It
// publishes ExperienceGained, then one LeveledUp per level. Then, if the
// creature can evolve (EvolutionService::prepare), it marks it pending.
//
// update() (stage EvolutionCheck) shows one pending evolution through
// IEvolutionPresenter when nothing else holds the game: no battle, no
// interaction script and no evolution playing (D69). The mark is cleared when
// it is shown, so a cancelled evolution comes back only after the next grant, or
// when that Pokemon leads again (checkAgain).
//
// Owned by GameSession, after health_ and evolution_. Registry is the
// session's World's and HealthService and EvolutionService the session's,
// all declared before it; the presenter is GameplayState's, which destroys
// the session first; the AssetDatabase, EventBus and GameConfig are
// PokemonGame's and outlive every session.
// ---------------------------------------------------------------------------
class ProgressionService
{
public:
    ProgressionService(engine::Registry &registry, HealthService &health, EvolutionService &evolution,
                       IEvolutionPresenter &presenter, const engine::AssetDatabase &assets, engine::EventBus &events,
                       const GameConfig &config);

    // The subscription captures `this`.
    ProgressionService(const ProgressionService &) = delete;
    ProgressionService &operator=(const ProgressionService &) = delete;

    // Gives `entity` `amount` exp (a command). Does nothing for an amount
    // below 1, or an entity without CreatureComponent and ExperienceComponent.
    // Exp stops at the start of level 100. Returns the exp added.
    int grant(engine::EntityID entity, int amount);

    // The exp `entity` still needs for its next level (0 at level 100, or
    // without a CreatureComponent and an ExperienceComponent). Debug F7 grants it.
    int toNextLevel(engine::EntityID entity) const;

    // Shows the oldest pending evolution unless `busy` (a battle or an
    // interaction script runs) or one is already playing. A mark on an entity
    // that can't evolve any more (gone, or changed) is dropped.
    void update(bool busy);

    // For when `entity` is another Pokemon than before (PartyService::lead): the
    // mark of the one it was is dropped, and it is marked if it can evolve as it is now.
    void checkAgain(engine::EntityID entity);

    // Whether `entity` waits to evolve.
    bool isPending(engine::EntityID entity) const;
    // Whether an evolution is playing (shown, its onDone not called yet).
    bool isEvolving() const { return evolving_; }

private:
    // Marks `entity` pending if it can evolve now.
    void markIfReady(engine::EntityID entity);

    engine::Registry &registry_;
    HealthService &health_;
    EvolutionService &evolution_;
    IEvolutionPresenter &presenter_;
    const engine::AssetDatabase &assets_;
    engine::EventBus &events_;
    const GameConfig &config_;
    std::vector<engine::EntityID> pending_; // oldest first, each once
    bool evolving_ = false;
    engine::LifetimeToken token_; // guards showEvolution's onDone
    engine::SubscriptionSet subs_;
};

} // namespace pokemon_rpg
