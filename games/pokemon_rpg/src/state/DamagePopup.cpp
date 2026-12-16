#include "pokemon_rpg/state/DamagePopup.h"

#include <format>

namespace pokemon_rpg
{
using engine::Color;

DamagePopup::Text DamagePopup::of(int amount, float effectiveness)
{
    constexpr Color kPlain = Color::White;
    constexpr Color kSuper{255, 200, 40};
    constexpr Color kWeak{190, 190, 190};

    if (effectiveness <= 0.f)
        return {"no effect", kWeak};
    if (effectiveness > 1.f)
        return {std::format("-{} super effective!", amount), kSuper};
    if (effectiveness < 1.f)
        return {std::format("-{} not very effective", amount), kWeak};
    return {std::format("-{}", amount), kPlain};
}

} // namespace pokemon_rpg
