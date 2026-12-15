#pragma once
#include <vector>
#include "engine/ecs/EntityID.h"
#include "engine/events/EventBus.h"

class AssetDatabase;
class HealthService;
class Registry;
struct GameConfig;

// ---------------------------------------------------------------------------
// ProgressionService — the only code that changes a creature's exp and level
// (docs/exp_evo ARCHITECTURE §5.2, D65).
//
// It subscribes to BattleEnded: a battle the player Won against a wild
// opponent gives the player the opponent's yield (Experience::yield of its
// species' baseExp and its level, the event carries both) times
// GameConfig::experience.scale, at least 1. Lost, Fled, Aborted and a tame
// opponent give nothing.
//
// grant() adds exp and, while it reaches the next level (up to 100), raises the
// level: StatsComponent is recomputed from the species at the new level and
// the max HP set through HealthService (the damage taken is kept). It
// publishes ExperienceGained, then one LeveledUp per level.
//
// Owned by GameSession, after health_. Registry is the session's World's and
// HealthService the session's, both declared before it; the AssetDatabase,
// EventBus and GameConfig are PokemonGame's and outlive every session.
// ---------------------------------------------------------------------------
class ProgressionService
{
public:
    ProgressionService(Registry &registry, HealthService &health, const AssetDatabase &assets, EventBus &events,
                       const GameConfig &config);

    // The subscription captures `this`.
    ProgressionService(const ProgressionService &) = delete;
    ProgressionService &operator=(const ProgressionService &) = delete;

    // Gives `entity` `amount` exp (a command). Does nothing for an amount
    // below 1, or an entity without CreatureComponent and ExperienceComponent.
    // Exp stops at the start of level 100. Returns the exp added.
    int grant(EntityID entity, int amount);

    // The exp `entity` still needs for its next level (0 at level 100, or
    // without a CreatureComponent and an ExperienceComponent). Debug F7 grants it.
    int toNextLevel(EntityID entity) const;

private:
    Registry &registry_;
    HealthService &health_;
    const AssetDatabase &assets_;
    EventBus &events_;
    const GameConfig &config_;
    std::vector<Subscription> subs_; // last: released first, before the members they reach
};
