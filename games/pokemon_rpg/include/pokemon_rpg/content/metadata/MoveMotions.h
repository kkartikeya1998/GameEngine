#pragma once

#include <string>

#include "pokemon_rpg/content/metadata/TypeRegistry.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// Move motions — how a move moves its user or what it throws, as parsed data
// (a move's "motion"). Plain, immutable after load. MotionRegistry (content)
// creates them from JSON, keyed by the "type" string; the domain runs them,
// keyed by the C++ type (D52). A new motion is a struct derived from
// MoveMotion and a parser (and validator) added to a MotionRegistry.
// ---------------------------------------------------------------------------
struct MoveMotion
{
    virtual ~MoveMotion() = default;
    std::string type; // the "type" string it was parsed from (set by the registry)
};

// "dash": the user rushes up to `range` tiles towards the aim at `speed`
// tiles/s and comes back (Tackle). Both > 0.
struct DashMotion : MoveMotion
{
    float range = 0.f; // tiles
    float speed = 0.f; // tiles/s
};

// A motion validator's TypeCheck: "motion.<field>: <message>".
using MotionCheck = TypeCheck;

// Move motion types by their "type" string.
class MotionRegistry : public TypeRegistry<MoveMotion>
{
public:
    MotionRegistry() : TypeRegistry({"motion", "motions"}) {}

    // dash.
    static MotionRegistry withBuiltinMotions();
};

} // namespace pokemon_rpg
