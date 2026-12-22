#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include "engine/assets/JsonReader.h"
#include "engine/assets/ValidationContext.h"
#include "engine/assets/metadata/AssetMetadataName.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"

namespace pokemon_rpg
{
// Which stats a move's damage uses (docs/05_battle §5.3): physical → Attack and
// Defense, special → Sp. Attack and Sp. Defense. "status" is reserved.
enum class MoveCategory { Physical, Special };

// How many moves a creature knows at most (move slots 1–4, D55).
inline constexpr std::size_t kMaxMoves = 4;

// The art of a move (its "effects", docs/15_move_effects): animation set ids, ""
// where it has none. Each is played by the set's clip of its name. `cast` is on
// the user during the windup and `hit` on whom the move hits, each played once.
// `travel` is what a "wave" or a "projectile" shows on its way and a "cone" while it
// blows; a dash shows none. The same set's clip "end", if it has one, is played where
// a wave or a cone is over, `burst` where a "burst" goes off, and
// `impact` where a projectile is, whatever it met: it stands in for `hit`, which a
// projectile can't have.
struct MoveEffects
{
    static constexpr const char *kCastClip = "cast";
    static constexpr const char *kTravelClip = "travel";
    static constexpr const char *kEndClip = "end"; // of `travel`
    static constexpr const char *kHitClip = "hit";
    static constexpr const char *kImpactClip = "impact";
    static constexpr const char *kBurstClip = "burst";

    std::string cast;
    std::string travel;
    std::string hit;
    std::string impact;
    std::string burst;
};

// ---------------------------------------------------------------------------
// MoveMetadata — one move (moves/<id>.move.json, D52): its name, type (a type
// id), category, power, cooldown, how far it pushes who it hits (knockback) and how
// it moves (motion). Damage reads only category, type and power; the motion is how it looks.
// ---------------------------------------------------------------------------
struct MoveMetadata : public engine::AssetMetadataName
{
    std::string type;
    MoveCategory category = MoveCategory::Physical;
    int power = 0;
    float cooldown = 0.f; // seconds of gameplay before the user's next move
    // How far a hit pushes its target away, in tiles, while it is hurt (D240). 0: it stands.
    float knockback = 0.f;
    // Shared because metadata is copied while loading; a motion is immutable.
    // Null only in a move that failed to parse.
    std::shared_ptr<const MoveMotion> motion;
    MoveEffects effects;

    // "name" defaults to the id, "knockback" to 0, "effects" and each key in it are optional;
    // the rest is required. "motion" is read through `motions`.
    static MoveMetadata read(engine::JsonReader &in, const std::string &id, const MotionRegistry &motions);
    // The type exists, power is 1–250, cooldown > 0, knockback >= 0 (how large it may
    // be depends on battle.hurtTime: SessionContent::checkKnockback), then the motion's
    // validator (e.g. dash range and speed > 0), the effects fit the motion (a
    // projectile or cone needs `travel`, a burst `burst`; only a projectile has `impact`, and no
    // `hit`; only a burst has `burst`), and their sets exist
    // (their clips: SessionContent::checkMoveEffects).
    static void validate(const MoveMetadata &move, engine::ValidationContext &ctx, const MotionRegistry &motions);
};

} // namespace pokemon_rpg
