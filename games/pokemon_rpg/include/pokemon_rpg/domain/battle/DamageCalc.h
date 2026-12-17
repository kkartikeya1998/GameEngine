#pragma once
#include <span>
#include <string>

namespace engine { class Random; }

namespace pokemon_rpg
{
struct TypeInfo;

// What one hit's damage depends on (docs/05_battle/ARCHITECTURE §5.3). attack
// and defense are Attack/Defense for a physical move, Sp. Attack/Sp. Defense
// for a special one.
struct DamageInput
{
    int level = 1;    // the attacker's
    int power = 0;    // the move's
    int attack = 1;   // the attacker's
    int defense = 1;  // the target's
    float stab = 1.f; // 1.5 if the move's type is one of the attacker's (stabFor)
    float effectiveness = 1.f;
    float roll = 1.f; // 0.85..1 (roll)
};

// The damage formula, pure (D51). Only BattleDirector applies the result.
namespace DamageCalc
{
    // ((2·level/5 + 2) · power · attack/defense / 50 + 2), in integer steps,
    // then × stab × effectiveness × roll, rounded down. At least 1 unless
    // effectiveness is 0 (an immune target takes nothing). A defense below 1
    // counts as 1.
    int damage(const DamageInput &in);

    // The product of the move type's multiplier against each of the target's
    // types (TypeInfo::multiplierAgainst): ×2, ×0.5 or ×0 each, ×1 otherwise.
    float effectiveness(const TypeInfo &moveType, std::span<const std::string> targetTypes);

    // 1.5 if `moveType` is one of `attackerTypes`, else 1.
    float stabFor(const std::string &moveType, std::span<const std::string> attackerTypes);

    // A uniform roll in 0.85..1.00, in steps of 0.01, from `random`.
    float roll(engine::Random &random);
}

} // namespace pokemon_rpg
