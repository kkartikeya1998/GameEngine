#pragma once

#include <string>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "engine/utility/TypeDispatcher.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{

/// @file
/// How a move's motion starts: the handler of each motion type (MoveRunner)
/// and what it is given (MoveStart).

/// What a motion handler needs to start a move: who uses which move, aimed
/// where (world px), the tile size (motions are in tiles) and the clip the
/// user plays meanwhile.
struct MoveStart
{
    engine::EntityID user;
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f aim{0.f, 0.f};
    float tileSize = 1.f;
    std::string clip = "walk";
};

/// How each move motion starts, keyed by its C++ type (the data comes from
/// MotionRegistry, D52), as StepHandlers runs interaction steps:
/// `add<TMotion>(handler)`, `find(motion)`, `missing(MotionRegistry::types())`
/// (engine::TypeDispatcher). A handler turns "user uses this move aimed there"
/// into ECS data (the dash adds a DashComponent); systems play it out. A
/// handler returns false if it couldn't start (the user lacks what the motion
/// needs). BattleDirector::useMove calls begin after its checks.
class MoveRunner : public engine::TypeDispatcher<MoveMotion, bool, const MoveStart &, engine::Registry &>
{
public:
    /// Starts `move`'s motion. False if it has no motion, no handler for its
    /// type, or the handler refused.
    bool begin(const MoveMetadata &move, const MoveStart &start, engine::Registry &registry) const;

    /// dash: a DashComponent from the user's position along normalize(aim −
    /// the centre of its box) (its facing if the aim is on the centre), with
    /// the motion's range, speed and reach in world px (an absent reach:
    /// kUnbounded) and its windup (Windup first if it is > 0).
    static MoveRunner withBuiltinMotions();
};

} // namespace pokemon_rpg
