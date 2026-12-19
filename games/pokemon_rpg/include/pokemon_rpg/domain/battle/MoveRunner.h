#pragma once

#include <optional>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "engine/utility/TypeDispatcher.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/ecs/actor/ActionComponent.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{

/// @file
/// How a move's motion starts: the handler of each motion type (MoveRunner)
/// and what it is given (MoveStart).

/// What a motion handler needs to start a move: who uses which move, aimed
/// where (world px) and the tile size (motions are in tiles).
struct MoveStart
{
    engine::EntityID user;
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f aim{0.f, 0.f};
    float tileSize = 1.f;
};

/// How each move motion starts, keyed by its C++ type (the data comes from
/// MotionRegistry, D52), as StepHandlers runs interaction steps:
/// `add<TMotion>(handler)`, `find(motion)`, `missing(MotionRegistry::types())`
/// (engine::TypeDispatcher). A handler turns "user uses this move aimed there"
/// into the motion's runtime state (the dash's DashState) from what the
/// registry holds, and adds nothing (D92): BattleDirector::useMove commits it
/// with ActorAction::start, after its checks, and systems play it out. A
/// handler returns nothing if it couldn't start (the user lacks what the
/// motion needs).
class MoveRunner
    : public engine::TypeDispatcher<MoveMotion, std::optional<MotionState>, const MoveStart &, const engine::Registry &>
{
public:
    /// The state `move`'s motion starts in. None if it has no motion, no
    /// handler for its type, or the handler refused. Changes nothing.
    std::optional<MotionState> prepare(const MoveMetadata &move, const MoveStart &start,
                                       const engine::Registry &registry) const;

    /// dash: a DashState from the user's position along normalize(aim −
    /// the centre of its box) (its facing if the aim is on the centre), with
    /// the motion's range, speed and reach in world px (an absent reach:
    /// kUnbounded) and its windup (Windup first if it is > 0). None without
    /// a PositionComponent.
    /// wave, projectile, burst, cone: a WaveState, ProjectileState, BurstState or
    /// ConeState towards the aim in the same way, in world px.
    static MoveRunner withBuiltinMotions();
};

} // namespace pokemon_rpg
