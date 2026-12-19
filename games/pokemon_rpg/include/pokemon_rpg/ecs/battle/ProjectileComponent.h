#pragma once
#include <optional>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/battle/CombatantComponent.h"

namespace pokemon_rpg
{
// What every projectile of a "projectile" move is like, in world px.
struct ProjectileShape
{
    float range = 0.f;  // how far it flies
    float speed = 0.f;  // px/s
    float size = 0.f;   // the side of the cube it hits with
    float height = 0.f; // its middle above its user's feet
};

// A projectile being cast (Ember): the motion of a UsingMove action until its
// windup is over and ProjectileSystem lets it go. The user may walk meanwhile.
struct ProjectileState
{
    engine::Vec2f dir{0.f, 1.f};      // unit vector towards the aim
    std::optional<engine::Vec2f> aim; // world px: `dir` turns to it as the user walks; none keeps `dir`
    float windup = 0.f;               // s left
    ProjectileShape shape;
};

// A projectile in flight, an entity of its own: its PositionComponent is the point
// on the ground under its middle. It has no collider: it is in nobody's way.
struct ProjectileComponent
{
    engine::EntityID attacker;
    BattleSide side = BattleSide::Player; // the attacker's
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f dir{0.f, 1.f};
    ProjectileShape shape;
    float z = 0.f;         // its middle; it keeps it until it hits (D189)
    float travelled = 0.f; // world px
};

// Where the impact of a projectile that is over goes, on an entity of its own (with its
// PositionComponent): the middle of whom it hit (D189), or else where it stopped. For
// its art only: it hits nobody. MoveEffectSystem turns it into the impact.
struct ProjectileEndComponent
{
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f dir{0.f, 1.f};
    float z = 0.f;
};

} // namespace pokemon_rpg
