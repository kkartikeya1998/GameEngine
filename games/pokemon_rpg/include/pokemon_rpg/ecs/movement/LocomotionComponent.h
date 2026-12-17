#pragma once

#include <cstdint>
#include <type_traits>
#include <variant>

namespace pokemon_rpg
{
// On its feet: it walks on what a walker may cross, and jumps (VerticalMotion's arc).
struct OnFoot
{
};

// On its wings (D110–D112): it hovers over the ground and water, never jumps.
// While `landing` it comes down to its floor, and is on foot at touchdown.
struct Flying
{
    bool landing = false;
};

using LocomotionMode = std::variant<OnFoot, Flying>;

// The name of a mode, for content and requests: the variant's alternatives in order.
enum class LocomotionKind : std::uint8_t
{
    OnFoot,
    Flying,
};

static_assert(std::is_same_v<std::variant_alternative_t<0, LocomotionMode>, OnFoot> &&
                  std::is_same_v<std::variant_alternative_t<1, LocomotionMode>, Flying> &&
                  std::variant_size_v<LocomotionMode> == 2,
              "LocomotionKind names LocomotionMode's alternatives in order");

inline LocomotionKind kindOf(const LocomotionMode &mode)
{
    return static_cast<LocomotionKind>(mode.index());
}

// A mode of that kind, as it starts.
inline LocomotionMode modeOf(LocomotionKind kind)
{
    switch (kind)
    {
        case LocomotionKind::Flying: return Flying{};
        case LocomotionKind::OnFoot:
        default:                     return OnFoot{};
    }
}

// The kinds an actor may be in: a small set over LocomotionKind.
class LocomotionKinds
{
public:
    constexpr LocomotionKinds() = default;
    constexpr explicit LocomotionKinds(LocomotionKind kind) { add(kind); }

    constexpr void add(LocomotionKind kind) { bits_ = static_cast<std::uint8_t>(bits_ | bit(kind)); }
    constexpr bool has(LocomotionKind kind) const { return (bits_ & bit(kind)) != 0; }
    constexpr bool operator==(const LocomotionKinds &) const = default;

private:
    static constexpr std::uint8_t bit(LocomotionKind kind)
    {
        return static_cast<std::uint8_t>(1u << static_cast<unsigned>(kind));
    }

    std::uint8_t bits_ = 0;
};

// ---------------------------------------------------------------------------
// LocomotionComponent — how an actor traverses the world (docs/11_actor_state,
// D90, D109): a behavioural mode, not physics. Its profile
// (LocomotionRules::profileOf) says what it may cross, whether it may jump,
// how its z moves and which clips its gait plays. Runtime only: every mover
// gets one from "movement" or "wander" (addMotion, D94), on foot unless its
// "locomotion" says otherwise.
// ---------------------------------------------------------------------------
struct LocomotionComponent
{
    LocomotionMode mode; // OnFoot
    // The kinds it may enter (the unlock, D110): its start mode's at least.
    LocomotionKinds modes{LocomotionKind::OnFoot};
};

} // namespace pokemon_rpg
