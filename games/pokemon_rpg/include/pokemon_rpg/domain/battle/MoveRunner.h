#pragma once

#include <concepts>
#include <functional>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>

#include "engine/assets/AssetHandle.h"
#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"

namespace engine { class Registry; }

namespace pokemon_rpg
{

// What a motion handler needs to start a move: who uses which move, aimed
// where (world px), the tile size (motions are in tiles) and the clip the
// user plays meanwhile.
struct MoveStart
{
    engine::EntityID user;
    engine::AssetHandle<MoveMetadata> move;
    engine::Vec2f aim{0.f, 0.f};
    float tileSize = 1.f;
    std::string clip = "walk";
};

// ---------------------------------------------------------------------------
// MoveRunner — how each move motion starts, keyed by its C++ type (the data
// comes from MotionRegistry, D52), as StepHandlers runs interaction steps.
// A handler turns "user uses this move aimed there" into ECS data (the dash
// adds a DashComponent); systems play it out. BattleDirector::useMove calls
// begin after its checks.
// ---------------------------------------------------------------------------
class MoveRunner
{
public:
    // Returns false if it couldn't start (the user lacks what the motion needs).
    template <typename TMotion>
    using Handler = std::function<bool(const TMotion &motion, const MoveStart &start, engine::Registry &registry)>;

    // Sets the handler of TMotion, replacing any earlier one.
    template <typename TMotion>
        requires std::derived_from<TMotion, MoveMotion>
    void add(Handler<TMotion> handler)
    {
        handlers_[std::type_index(typeid(TMotion))] =
            [handler = std::move(handler)](const MoveMotion &motion, const MoveStart &start, engine::Registry &registry)
        { return handler(static_cast<const TMotion &>(motion), start, registry); }; // looked up by typeid(motion)
    }

    // Starts `move`'s motion. False if it has no motion, no handler for its
    // type, or the handler refused.
    bool begin(const MoveMetadata &move, const MoveStart &start, engine::Registry &registry) const;

    // dash: a DashComponent from the user's position along normalize(aim −
    // the centre of its box) (its facing if the aim is on the centre), with
    // the motion's range and speed in world px.
    static MoveRunner withBuiltinMotions();

private:
    using AnyHandler = std::function<bool(const MoveMotion &, const MoveStart &, engine::Registry &)>;
    std::unordered_map<std::type_index, AnyHandler> handlers_;
};

} // namespace pokemon_rpg
