#include "pokemon_rpg/content/metadata/Species.h"

#include <format>
#include "pokemon_rpg/content/metadata/ItemMetadata.h"
#include "pokemon_rpg/content/metadata/MoveMetadata.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"

namespace pokemon_rpg
{
using engine::JsonReader;
using engine::ValidationContext;

Species Species::read(JsonReader &in, const std::string &id)
{
    Species species;
    species.name = in.optional("name", id);
    species.types = in.required<std::vector<std::string>>("types");
    species.height = in.required<float>("height");
    JsonReader base = in.child("base");
    species.base.hp = base.required<int>("hp");
    species.base.attack = base.required<int>("attack");
    species.base.defense = base.required<int>("defense");
    species.base.spAttack = base.required<int>("spAttack");
    species.base.spDefense = base.required<int>("spDefense");
    species.base.speed = base.required<int>("speed");
    base.finish();
    species.moves = in.required<std::vector<std::string>>("moves");
    species.baseExp = in.required<int>("baseExp");
    species.growth = in.oneOf<Growth>("growth", {{"fast", Growth::Fast},
                                                 {"mediumFast", Growth::MediumFast},
                                                 {"mediumSlow", Growth::MediumSlow},
                                                 {"slow", Growth::Slow}});
    if (in.contains("evolution"))
    {
        JsonReader evolution = in.child("evolution");
        species.evolution = Evolution{evolution.required<std::string>("into"), evolution.required<int>("level")};
        evolution.finish();
    }
    if (in.contains("drops"))
        in.forEachObject("drops", [&species](JsonReader &drop)
        {
            ItemDrop entry;
            entry.item = drop.required<std::string>("item");
            entry.quantity = drop.optional("quantity", entry.quantity);
            entry.chance = drop.required<float>("chance");
            species.drops.push_back(std::move(entry));
        });
    return species;
}

void Species::validate(const Species &species, ValidationContext &ctx)
{
    if (species.types.empty() || species.types.size() > 2)
        ctx.errorAt("types", std::format("needs 1 or 2 types (got {})", species.types.size()));
    for (std::size_t i = 0; i < species.types.size(); ++i)
    {
        const std::string field = std::format("types[{}]", i);
        (void)ctx.require<TypeInfo>(species.types[i], field); // only that it exists
        if (i > 0 && species.types[i] == species.types[0])
            ctx.errorAt(field, std::format("'{}' is listed twice", species.types[i]));
    }

    if (!(species.height > 0.f))
        ctx.errorAt("height", std::format("must be > 0 (got {})", species.height));

    if (species.moves.empty() || species.moves.size() > kMaxMoves)
        ctx.errorAt("moves", std::format("needs 1 to {} moves (got {})", kMaxMoves, species.moves.size()));
    for (std::size_t i = 0; i < species.moves.size(); ++i)
        (void)ctx.require<MoveMetadata>(species.moves[i], std::format("moves[{}]", i)); // only that it exists

    const BaseStats &b = species.base;
    for (const auto &[key, value] : {std::pair{"hp", b.hp}, std::pair{"attack", b.attack},
                                     std::pair{"defense", b.defense}, std::pair{"spAttack", b.spAttack},
                                     std::pair{"spDefense", b.spDefense}, std::pair{"speed", b.speed}})
        if (value < 1 || value > 255)
            ctx.errorAt(std::format("base.{}", key), std::format("must be between 1 and 255 (got {})", value));

    if (species.baseExp < 1 || species.baseExp > 1000)
        ctx.errorAt("baseExp", std::format("must be between 1 and 1000 (got {})", species.baseExp));

    if (const auto &evolution = species.evolution)
    {
        if (evolution->into == ctx.id())
            ctx.errorAt("evolution.into", "a species can't evolve into itself");
        else
            (void)ctx.require<Species>(evolution->into, "evolution.into"); // only that it exists
        if (evolution->level < 2 || evolution->level > 100)
            ctx.errorAt("evolution.level", std::format("must be between 2 and 100 (got {})", evolution->level));
    }

    for (std::size_t i = 0; i < species.drops.size(); ++i)
    {
        const ItemDrop &drop = species.drops[i];
        (void)ctx.require<ItemMetadata>(drop.item, std::format("drops[{}].item", i)); // only that it exists
        if (drop.quantity < 1)
            ctx.errorAt(std::format("drops[{}].quantity", i), std::format("must be >= 1 (got {})", drop.quantity));
        if (!(drop.chance > 0.f && drop.chance <= 1.f))
            ctx.errorAt(std::format("drops[{}].chance", i), std::format("must be > 0 and <= 1 (got {})", drop.chance));
    }
}

} // namespace pokemon_rpg
