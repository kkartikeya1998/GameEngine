#pragma once
#include <optional>
#include <vector>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"

namespace pokemon_rpg
{
// What every burst of a "burst" move is like, in world px and seconds.
struct BurstShape
{
    engine::Vec2f radii{0.f, 0.f}; // of its ellipse on the ground, to the sides and up and down
    float height = 0.f;            // it hits up to this far above its bottom
    float delay = 0.f;             // s before it reaches anything
    float grow = 0.f;              // s from nothing to `radii`; 0: at once
    bool groundOnly = false;       // it hits only who stands on the map's ground (D178)
};

// A burst being cast (Lava Plume, Whirlpool): the motion of a UsingMove action until
// its windup is over and BurstSystem lets it go off. The user may walk meanwhile.
struct BurstState
{
    engine::Vec2f dir{0.f, 1.f};      // unit vector towards the aim
    std::optional<engine::Vec2f> aim; // world px; none keeps `dir`
    float windup = 0.f;               // s left
    float range = 0.f;                // how far away it may go off; 0: around its user
    BurstShape shape;
};

// A burst that has gone off, an entity of its own: its PositionComponent is the middle
// of its ellipse. It stays there and has no collider: it is in nobody's way.
struct BurstComponent
{
    engine::EntityID attacker;
    BattleSide side = BattleSide::Player; // the attacker's
    engine::AssetHandle<MoveMetadata> move;
    BurstShape shape;
    float z = 0.f;                     // its bottom: where the attacker's feet were; 0 if groundOnly
    float age = 0.f;                   // s
    std::vector<engine::EntityID> hit; // each is hit once
};

// Where a burst went off, on an entity of its own (with its PositionComponent), for its
// art only. MoveEffectSystem turns it into the art, which plays on however the burst ends.
struct BurstStartComponent
{
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f radii{0.f, 0.f};
    float z = 0.f;
};

} // namespace pokemon_rpg
