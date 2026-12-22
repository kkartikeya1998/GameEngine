#pragma once
#include <concepts>

#include "engine/math/Vec2.h"

namespace engine
{
// ---------------------------------------------------------------------------
// Slide — one step of a body that slides along what is in its way (D239). It
// knows places only: what is free is the caller's question, and so is storing
// where the body ends. Pure.
// ---------------------------------------------------------------------------
namespace Slide
{
    struct Result
    {
        Vec2f at;              // where it ends
        bool blockedX = false; // it asked to move along x and couldn't
        bool blockedY = false;
    };

    // One step from `from` by `delta`: along x, then along y from where that
    // ended. An axis is taken whole or not at all. isFree(from, to) says whether
    // the step between them is allowed; it isn't asked for an axis without a
    // way. Nothing is swept: a step longer than the body can skip what is thin.
    template <std::predicate<Vec2f, Vec2f> IsFree>
    Result move(Vec2f from, Vec2f delta, IsFree &&isFree)
    {
        Result result{from};
        const auto tryStep = [&](Vec2f step)
        {
            const Vec2f to = result.at + step;
            if (!isFree(result.at, to))
                return false;
            result.at = to;
            return true;
        };
        if (delta.x != 0.f)
            result.blockedX = !tryStep({delta.x, 0.f});
        if (delta.y != 0.f)
            result.blockedY = !tryStep({0.f, delta.y});
        return result;
    }
}

} // namespace engine
