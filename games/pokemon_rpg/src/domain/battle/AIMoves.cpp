#include "pokemon_rpg/domain/battle/AIMoves.h"

#include "engine/assets/AssetDatabase.h"
#include "engine/physics/Volume.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMotions.h"
#include "pokemon_rpg/ecs/battle/AreaHits.h"
#include "pokemon_rpg/ecs/battle/MovesetComponent.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::ZSpan;

namespace AIMoves
{
namespace
{
    // As for AreaHits: only what is as high as the move is in its way.
    void setArea(AIMove &move, float height)
    {
        const ZSpan top = AreaHits::topOf(0.f, height);
        move.bottom = top.bottom;
        move.top = top.top;
    }
}

std::optional<AIMove> of(const MoveMotion &motion, std::size_t slot, float tileSize)
{
    AIMove move;
    move.slot = slot;
    if (const auto *dash = dynamic_cast<const DashMotion *>(&motion))
    {
        move.kind = AIMove::Kind::Dash;
        move.range = dash->range * tileSize;
        move.delay = dash->windup;
        move.speed = dash->speed * tileSize;
        return move;
    }
    if (const auto *wave = dynamic_cast<const WaveMotion *>(&motion))
    {
        move.kind = AIMove::Kind::Wave;
        move.range = wave->range * tileSize;
        move.size = wave->width * tileSize;
        move.depth = wave->depth * tileSize;
        move.top = wave->height * tileSize;
        move.delay = wave->windup;
        move.speed = wave->speed * tileSize;
        return move;
    }
    if (const auto *projectile = dynamic_cast<const ProjectileMotion *>(&motion))
    {
        move.kind = AIMove::Kind::Projectile;
        move.range = projectile->range * tileSize;
        move.size = projectile->size * tileSize;
        move.bottom = (projectile->height - projectile->size / 2.f) * tileSize;
        move.top = (projectile->height + projectile->size / 2.f) * tileSize;
        move.delay = projectile->windup;
        move.speed = projectile->speed * tileSize;
        return move;
    }
    if (const auto *burst = dynamic_cast<const BurstMotion *>(&motion))
    {
        move.kind = burst->range ? AIMove::Kind::BurstAt : AIMove::Kind::BurstAround;
        move.range = burst->range.value_or(0.f) * tileSize;
        move.radii = {burst->radius * tileSize, burst->radiusY * tileSize};
        setArea(move, burst->height * tileSize);
        move.delay = burst->windup + burst->delay;
        return move;
    }
    if (const auto *cone = dynamic_cast<const ConeMotion *>(&motion))
    {
        move.kind = AIMove::Kind::Cone;
        move.range = cone->range * tileSize;
        move.size = cone->width * tileSize;
        setArea(move, cone->height * tileSize);
        move.delay = cone->windup;
        move.speed = cone->speed * tileSize;
        return move;
    }
    return std::nullopt;
}

std::vector<AIMove> of(const MovesetComponent &moveset, const AssetDatabase &assets, float tileSize)
{
    std::vector<AIMove> moves;
    for (std::size_t slot = 0; slot < moveset.count; ++slot)
    {
        if (!moveset.slots[slot].valid())
            continue;
        const MoveMetadata &metadata = assets.get(moveset.slots[slot]);
        if (!metadata.motion)
            continue;
        if (const std::optional<AIMove> move = of(*metadata.motion, slot, tileSize))
            moves.push_back(*move);
    }
    return moves;
}
} // namespace AIMoves

} // namespace pokemon_rpg
