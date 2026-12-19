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
// What every wave of a "wave" move is like, in world px.
struct WaveShape
{
    float range = 0.f;  // how far it travels
    float speed = 0.f;  // px/s
    float width = 0.f;  // of its footprint, across its way
    float depth = 0.f;  // of its footprint, along its way
    float height = 0.f; // it hits up to this far above its bottom
};

// A wave being cast (Surf): the motion of a UsingMove action until its windup
// is over and WaveSystem lets the wave go. The user may walk meanwhile.
struct WaveState
{
    engine::Vec2f dir{0.f, 1.f};      // unit vector towards the aim
    std::optional<engine::Vec2f> aim; // world px: `dir` turns to it as the user walks; none keeps `dir`
    float windup = 0.f;               // s left
    WaveShape shape;
};

// A wave under way, an entity of its own: its PositionComponent is the middle of
// its footprint. It has no collider: nothing stops it and it is in nobody's way.
struct WaveComponent
{
    engine::EntityID attacker;
    BattleSide side = BattleSide::Player; // the attacker's
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f dir{0.f, 1.f};
    WaveShape shape;
    float z = 0.f;         // its bottom: where the attacker's feet were
    float travelled = 0.f; // world px
    std::vector<engine::EntityID> hit; // each is hit once
};

// Where a wave was over, on an entity of its own (with its PositionComponent), for
// its art only: it hits nobody. MoveEffectSystem turns it into the wave's end.
struct WaveEndComponent
{
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f dir{0.f, 1.f};
    float z = 0.f;
    WaveShape shape;
};

} // namespace pokemon_rpg
