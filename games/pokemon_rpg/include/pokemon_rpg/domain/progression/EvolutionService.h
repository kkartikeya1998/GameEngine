#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/utility/LifetimeToken.h"

namespace engine { class AssetDatabase; }
namespace engine { class EventBus; }
namespace engine { class Registry; }

namespace pokemon_rpg
{
class HealthService;
struct Species;

// Puts the form (the look: sprite, animation, collider, health bar anchor;
// prefabs/forms/<id>, D64) of the species `speciesId` on `entity`, keeping
// its other components. Bound by GameSession over SessionContent::forms.
using FormApplyFn = std::function<void(engine::EntityID entity, const std::string &speciesId)>;

// What an evolution screen needs: who evolves, from what into what (the
// species' handles and names).
struct EvolutionView
{
    engine::EntityID entity;
    engine::AssetHandle<Species> from;
    engine::AssetHandle<Species> into;
    std::string fromName;
    std::string intoName;
};

// ---------------------------------------------------------------------------
// EvolutionService — the only code that evolves a creature, so that changes the
// species of one (docs/exp_evo ARCHITECTURE §5.3, D69; that the player is
// another Pokemon than before is PartyService's). A creature can evolve when its
// species has an "evolution" and its level is at or past the evolution's level.
//
// The presenter that plays an evolution (IEvolutionPresenter) drives it:
// setWhite and showForm while the animation runs, then commit or cancel.
// commit keeps the level, the exp, the moves and the HP damage taken; it
// recomputes the stats and types from the new species at the same level,
// raises the max HP through HealthService, puts the new form on and publishes
// Evolved. cancel puts the old form back. Neither leaves a
// SpriteFlashComponent. The next evolution is asked for by ProgressionService
// after the next grant (a cancelled one comes back after the next win).
//
// Owned by GameSession, after health_. Registry is the session's World's and
// HealthService the session's, both declared before it; the AssetDatabase and
// EventBus are PokemonGame's and outlive every session. applyForm is bound by
// GameSession to its own content.
// ---------------------------------------------------------------------------
class EvolutionService
{
public:
    EvolutionService(engine::Registry &registry, HealthService &health, const engine::AssetDatabase &assets, engine::EventBus &events,
                     FormApplyFn applyForm);

    // The evolution `entity` can make now, or none: no CreatureComponent, a
    // species without "evolution", or a level below it.
    std::optional<EvolutionView> prepare(engine::EntityID entity) const;

    // How white `entity` is drawn (SpriteFlashComponent), clamped to 0..1.
    void setWhite(engine::EntityID entity, float white);

    // Puts on `entity` the form of its evolution (`evolved`) or of its
    // current species. Nothing if it can't evolve, for `evolved`.
    void showForm(engine::EntityID entity, bool evolved);

    // Evolves `entity` (see above). Returns false, changing nothing, if it
    // can't evolve.
    bool commit(engine::EntityID entity);

    // Puts the current species' form back and removes the flash.
    void cancel(engine::EntityID entity);

    // Expires when this service is destroyed (with its session). A screen that
    // holds the service checks it before every call.
    engine::LifetimeToken::Watch token() const { return token_.watch(); }

private:
    engine::Registry &registry_;
    HealthService &health_;
    const engine::AssetDatabase &assets_;
    engine::EventBus &events_;
    FormApplyFn applyForm_;
    engine::LifetimeToken token_; // what token() watches
};

} // namespace pokemon_rpg
