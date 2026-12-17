#pragma once
#include "pokemon_rpg/content/metadata/Species.h"

namespace pokemon_rpg
{
// A creature's stats at a level, from its species' base stats (docs/05_battle
// §5.3). Integer maths, as the formula is usually given:
//   HP    = 2·base·level / 100 + level + 10
//   other = 2·base·level / 100 + 5
struct CreatureStatValues
{
    int maxHP = 0;
    int attack = 0;
    int defense = 0;
    int spAttack = 0;
    int spDefense = 0;
    int speed = 0;
};

namespace CreatureStats
{
    constexpr int hpAt(int base, int level) { return 2 * base * level / 100 + level + 10; }
    constexpr int statAt(int base, int level) { return 2 * base * level / 100 + 5; }

    constexpr CreatureStatValues at(const BaseStats &base, int level)
    {
        return CreatureStatValues{hpAt(base.hp, level),          statAt(base.attack, level),
                                  statAt(base.defense, level),   statAt(base.spAttack, level),
                                  statAt(base.spDefense, level), statAt(base.speed, level)};
    }
}

} // namespace pokemon_rpg
