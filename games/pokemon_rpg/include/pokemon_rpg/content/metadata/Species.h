#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "engine/assets/JsonReader.h"
#include "engine/assets/ValidationContext.h"
#include "engine/assets/metadata/AssetMetadataName.h"

namespace pokemon_rpg
{
// A species' base stats (docs/05_battle §3.2). Each is 1–255.
struct BaseStats
{
    int hp = 0;
    int attack = 0;
    int defense = 0;
    int spAttack = 0;
    int spDefense = 0;
    int speed = 0;
};

// How fast a species levels: the total exp a level needs follows one of the
// classic curves (ecs/battle/Experience.h).
enum class Growth : std::uint8_t
{
    Fast,
    MediumFast,
    MediumSlow,
    Slow,
};

// What a species evolves into, and at which level (docs/06_exp_evo §3.1).
struct Evolution
{
    std::string into; // a species id
    int level = 0;    // 2–100
};

// One thing a beaten one may leave on the ground (docs/16_battle_state BS07).
struct ItemDrop
{
    std::string item;   // an item id
    int quantity = 1;   // >= 1
    float chance = 0.f; // above 0, at most 1 (always)
};

// ---------------------------------------------------------------------------
// Species — one kind of creature (species/<id>.species.json): its name, one or
// two types (type ids), how tall it is (what it is drawn at: import_pokemon.py makes the
// scale of its picture and box from it, D208), its base stats and the moves it knows (move ids), the
// exp it yields (baseExp) and how fast it levels (growth), what it evolves
// into and what it may drop. A creature's stats at a level come from CreatureStats::at, so no stat
// is written twice.
// ---------------------------------------------------------------------------
struct Species : public engine::AssetMetadataName
{
    std::vector<std::string> types;
    float height = 0.f; // metres, > 0
    BaseStats base;
    std::vector<std::string> moves; // slot order, 1–4; a creature's "moves" replaces them
    int baseExp = 0;
    Growth growth = Growth::MediumFast;
    std::optional<Evolution> evolution;
    std::vector<ItemDrop> drops; // each is rolled on its own (DropService)

    // "name" defaults to the id; "types", "height", "base" (all six stats), "moves", "baseExp" and
    // "growth" are required; "evolution" ({"into", "level"}) and
    // "drops" (a list of {"item", "quantity", "chance"}, the quantity 1 if left out) are optional.
    static Species read(engine::JsonReader &in, const std::string &id);
    // 1 or 2 types, each naming a type and not repeated; a height above 0; every base stat between 1 and 255;
    // 1–4 moves, each naming a move; baseExp 1–1000; an evolution into another species
    // (not itself) at a level 2–100; each drop names an item, with a quantity from 1 and
    // a chance above 0 and at most 1. A cycle along "into", a missing form and an item without a prefab are checked
    // by SessionContent, which sees every species and the prefabs.
    static void validate(const Species &species, engine::ValidationContext &ctx);
};

} // namespace pokemon_rpg
