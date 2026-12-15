#pragma once
#include <string>
#include <vector>
#include "engine/assets/JsonReader.h"
#include "engine/assets/ValidationContext.h"
#include "engine/assets/metadata/AssetMetadataName.h"

// A species' base stats (docs/battle §3.2). Each is 1–255.
struct BaseStats
{
    int hp = 0;
    int attack = 0;
    int defense = 0;
    int spAttack = 0;
    int spDefense = 0;
    int speed = 0;
};

// ---------------------------------------------------------------------------
// Species — one kind of creature (species/<id>.species.json): its name, one or
// two types (type ids), its base stats and the moves it knows (move ids). A creature's stats at a level come
// from CreatureStats::at, so no stat is written twice.
// ---------------------------------------------------------------------------
struct Species : public AssetMetadataName
{
    std::vector<std::string> types;
    BaseStats base;
    std::vector<std::string> moves; // slot order, 1–4; a creature's "moves" replaces them

    // "name" defaults to the id; "types", "base" (all six stats) and "moves" are required.
    static Species read(JsonReader &in, const std::string &id);
    // 1 or 2 types, each naming a type and not repeated; every base stat between 1 and 255;
    // 1–4 moves, each naming a move.
    static void validate(const Species &species, ValidationContext &ctx);
};
