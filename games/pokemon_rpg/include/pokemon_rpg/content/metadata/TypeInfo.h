#pragma once
#include <string>
#include <vector>
#include "engine/assets/JsonReader.h"
#include "engine/assets/ValidationContext.h"
#include "engine/assets/metadata/AssetMetadataName.h"

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// TypeInfo — one creature type (types/<id>.type.json, docs/05_battle §3.1): how a
// move of this type does against each defending type. The type chart is the
// union of every type file; a defending type in none of the lists takes ×1.
// References are type ids (the file path), checked in the link phase.
// ---------------------------------------------------------------------------
struct TypeInfo : public engine::AssetMetadataName
{
    std::vector<std::string> strong; // ×2 against these
    std::vector<std::string> weak;   // ×0.5
    std::vector<std::string> immune; // ×0

    // How much a move of this type does against `defendingType` (a type id).
    float multiplierAgainst(const std::string &defendingType) const;

    // "name" defaults to the id; the three lists default to empty.
    static TypeInfo read(engine::JsonReader &in, const std::string &id);
    // Every listed id names a type, and no type is listed twice (in one list or
    // across them).
    static void validate(const TypeInfo &type, engine::ValidationContext &ctx);
};

} // namespace pokemon_rpg
