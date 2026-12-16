#include "pokemon_rpg/domain/battle/DamageCalc.h"

#include <algorithm>
#include <cmath>

#include "engine/utility/Random.h"
#include "pokemon_rpg/content/metadata/TypeInfo.h"

namespace pokemon_rpg
{
using engine::Random;

int DamageCalc::damage(const DamageInput &in)
{
    if (in.effectiveness <= 0.f)
        return 0;
    const int defense = std::max(1, in.defense);
    const int base = (2 * in.level / 5 + 2) * in.power * in.attack / defense / 50 + 2;
    const float scaled = static_cast<float>(base) * in.stab * in.effectiveness * in.roll;
    return std::max(1, static_cast<int>(std::floor(scaled)));
}

float DamageCalc::effectiveness(const TypeInfo &moveType, std::span<const std::string> targetTypes)
{
    float product = 1.f;
    for (const std::string &type : targetTypes)
        product *= moveType.multiplierAgainst(type);
    return product;
}

float DamageCalc::stabFor(const std::string &moveType, std::span<const std::string> attackerTypes)
{
    return std::ranges::find(attackerTypes, moveType) != attackerTypes.end() ? 1.5f : 1.f;
}

float DamageCalc::roll(Random &random)
{
    return static_cast<float>(random.range(85, 100)) / 100.f;
}

} // namespace pokemon_rpg
