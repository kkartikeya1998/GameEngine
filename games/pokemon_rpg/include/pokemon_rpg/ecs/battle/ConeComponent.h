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
// What the jet of a "cone" move is like, in world px and seconds.
struct ConeShape
{
    float range = 0.f;    // how far it goes from its user
    float width = 0.f;    // across its far end
    float speed = 0.f;    // px/s, of its front on the way out
    float duration = 0.f; // s it blows
    float height = 0.f;   // it hits up to this far above its user's feet
};

// A cone (Flamethrower): the motion of a UsingMove action through its windup and for as
// long as it blows, so a hit on its user ends it. The user may walk all the while.
struct ConeState
{
    engine::Vec2f dir{0.f, 1.f};      // unit vector towards the aim
    std::optional<engine::Vec2f> aim; // world px: `dir` turns to it as the user walks; none keeps `dir`
    float windup = 0.f;               // s left
    bool blowing = false;             // the windup is over: there is a ConeComponent
    ConeShape shape;
};

// The jet of a cone that blows, an entity of its own which goes with its user: its
// PositionComponent is its tip, at the edge of its user's footprint.
struct ConeComponent
{
    engine::EntityID attacker;
    BattleSide side = BattleSide::Player; // the attacker's
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f dir{0.f, 1.f};
    ConeShape shape;
    float z = 0.f;                     // its user's feet
    float age = 0.f;                   // s
    std::vector<engine::EntityID> hit; // each is hit once
};

// Where a cone that had come all the way out was over, on an entity of its own (with its
// PositionComponent), for its art only. MoveEffectSystem turns it into the cone's end.
struct ConeEndComponent
{
    engine::EntityID user; // may be gone
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f dir{0.f, 1.f};
    ConeShape shape;
    float z = 0.f;
};

} // namespace pokemon_rpg
