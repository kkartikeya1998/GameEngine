#pragma once
#include <string>

#include "engine/render/Color.h"

namespace pokemon_rpg
{
// What the popup above a hit combatant says (B08): "-12", "-24 super
// effective!", "-5 not very effective" or "no effect", and its colour.
// Pure, so it can be tested without a session.
namespace DamagePopup
{
    struct Text
    {
        std::string text;
        engine::Color color;
    };

    // `effectiveness` is CombatantDamaged::effectiveness: > 1 super effective,
    // < 1 not very, 0 no effect.
    Text of(int amount, float effectiveness);
}

} // namespace pokemon_rpg
