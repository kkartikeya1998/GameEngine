#include "pokemon_rpg/content/metadata/MoveMetadata.h"

#include <format>
#include "engine/assets/metadata/AnimationSet.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"

namespace pokemon_rpg
{
using engine::AnimationSet;
using engine::JsonReader;
using engine::ValidationContext;

MoveMetadata MoveMetadata::read(JsonReader &in, const std::string &id, const MotionRegistry &motions)
{
    MoveMetadata move;
    move.name = in.optional("name", id);
    move.type = in.required<std::string>("type");
    enum class Category { Physical, Special, Status };
    const Category category = in.oneOf<Category>(
        "category", {{"physical", Category::Physical}, {"special", Category::Special}, {"status", Category::Status}});
    if (category == Category::Status)
        in.error("category", "status moves aren't supported yet");
    move.category = category == Category::Special ? MoveCategory::Special : MoveCategory::Physical;
    move.power = in.required<int>("power");
    move.cooldown = in.required<float>("cooldown");
    move.knockback = in.optional("knockback", 0.f);
    move.motion = motions.parseEntry(in, "motion");
    if (in.contains("effects"))
    {
        JsonReader effects = in.child("effects");
        move.effects.cast = effects.optional<std::string>("cast", "");
        move.effects.travel = effects.optional<std::string>("travel", "");
        move.effects.hit = effects.optional<std::string>("hit", "");
        move.effects.impact = effects.optional<std::string>("impact", "");
        move.effects.burst = effects.optional<std::string>("burst", "");
        effects.finish();
    }
    return move;
}

void MoveMetadata::validate(const MoveMetadata &move, ValidationContext &ctx, const MotionRegistry &motions)
{
    (void)ctx.require<TypeInfo>(move.type, "type"); // only that it exists
    if (move.power < 1 || move.power > 250)
        ctx.errorAt("power", std::format("must be between 1 and 250 (got {})", move.power));
    if (!(move.cooldown > 0.f))
        ctx.errorAt("cooldown", std::format("must be > 0 (got {})", move.cooldown));
    if (!(move.knockback >= 0.f))
        ctx.errorAt("knockback", std::format("must be >= 0 (got {})", move.knockback));
    if (move.motion)
        motions.validateEntry(*move.motion, ctx, "motion");
    if (dynamic_cast<const ProjectileMotion *>(move.motion.get()))
    {
        if (move.effects.travel.empty())
            ctx.errorAt("effects.travel", "a projectile needs one, or it can't be seen");
        if (!move.effects.hit.empty())
            ctx.errorAt("effects.hit", "a projectile shows its 'impact' where it hits");
    }
    else if (!move.effects.impact.empty())
        ctx.errorAt("effects.impact", "only a projectile has one");
    if (dynamic_cast<const ConeMotion *>(move.motion.get()) && move.effects.travel.empty())
        ctx.errorAt("effects.travel", "a cone needs one, or it can't be seen");
    if (dynamic_cast<const BurstMotion *>(move.motion.get()))
    {
        if (move.effects.burst.empty())
            ctx.errorAt("effects.burst", "a burst needs one, or it can't be seen");
    }
    else if (!move.effects.burst.empty())
        ctx.errorAt("effects.burst", "only a burst has one");
    const auto requireSet = [&ctx](const std::string &set, const char *field)
    {
        if (!set.empty())
            (void)ctx.require<AnimationSet>(set, field); // only that it exists
    };
    requireSet(move.effects.cast, "effects.cast");
    requireSet(move.effects.travel, "effects.travel");
    requireSet(move.effects.hit, "effects.hit");
    requireSet(move.effects.impact, "effects.impact");
    requireSet(move.effects.burst, "effects.burst");
}

} // namespace pokemon_rpg
