#pragma once

#include <optional>
#include <vector>

#include "engine/ecs/EntityID.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "engine/ecs/components/PositionComponent.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/domain/battle/IBattleStage.h"
#include "pokemon_rpg/ecs/movement/ElevationComponent.h"

namespace engine { class Registry; }
namespace engine { class SpatialIndex; }

namespace pokemon_rpg
{
class HealthService;
class INavigationQuery;
struct BattleArea;
struct BattleBounds;
struct SessionContent;

// ---------------------------------------------------------------------------
// BattleStage: the session's IBattleStage, the world around a battle with a
// venue (trainer_battle T06a, D147). The only code that hides, brings back or
// places anyone for a battle, and the only writer of BattleBounds.
//
// While one runs, only the active fighters are on its field (D157): the
// bystanders (creatures and NPCs whose box reaches into the field), the
// opponents still to come and the beaten ones are away (Presence, D148). Props,
// items and signs stay.
//
// What must come back is kept here, not worked out again: who was made, who
// stood where (with facing and height), and who was sent away. Each call is safe
// to repeat and with someone in it gone; leave without an enter only
// destroys who was made.
//
// Owned by GameSession. The registry (its World's), the index, the navigation,
// the bounds and the HealthService are the session's, declared before this; the
// content is PokemonGame's and outlives every session.
// ---------------------------------------------------------------------------
class BattleStage final : public IBattleStage
{
public:
    // `navigation` must ask `bounds`. `tileSize`: world px.
    BattleStage(engine::Registry &registry, engine::SpatialIndex &spatial, const INavigationQuery &navigation,
                BattleBounds &bounds, HealthService &health, const SessionContent &content, float tileSize);

    // `leader`, which stays where it is, then its members
    // (SessionContent::teams), made with their species' form, away.
    std::vector<engine::EntityID> makeParty(engine::EntityID leader) override;

    // Bystanders go; everyone in `setup` leaves their place, which is kept; the
    // edge is set, with all of them as fighters; the player and the first
    // opponents appear at their side's place, on the ground, facing each other.
    void enter(const BattleSetup &setup) override;

    // On the ground too, facing the player's side.
    void bringIn(engine::EntityID opponent, engine::Vec2f place) override;

    // Away until leave, if it isn't destroyed by then.
    void takeOut(engine::EntityID opponent) override;

    // The edge is gone, who was made is destroyed, then everyone of `setup` is back
    // where they stood, as they stood, then the bystanders; each at the nearest free
    // spot if someone stands there by now. A team's leader has full HP (D157).
    void leave() override;

    // Also called by GameSession as it enters a scene, before anything there
    // asks the navigation.
    void forget() override;

private:
    // Where someone in the battle stood before enter.
    struct Stood
    {
        engine::EntityID id;
        engine::PositionComponent position;
        std::optional<engine::DirectionComponent> direction;
        std::optional<ElevationComponent> elevation; // they may have been in a jump, or on a rock
    };

    void sendBystandersAway(const BattleArea &area, const std::vector<engine::EntityID> &fighters);
    // Takes `id` from where it is, if anywhere, to `place` or the nearest free spot in the field.
    void appear(engine::EntityID id, engine::Vec2f place);
    // Turns `id` to the nearest of `others` that is in the world.
    void face(engine::EntityID id, const std::vector<engine::EntityID> &others);

    engine::Registry &registry_;
    engine::SpatialIndex &spatial_;
    const INavigationQuery &navigation_;
    BattleBounds &bounds_;
    HealthService &health_;
    const SessionContent &content_;
    float tileSize_;

    std::vector<engine::EntityID> made_;       // by makeParty, until leave
    std::vector<Stood> stood_;                 // the player's side first
    std::vector<engine::EntityID> bystanders_; // sent away
    std::vector<engine::EntityID> playerSide_; // whom a new opponent faces
};

} // namespace pokemon_rpg
