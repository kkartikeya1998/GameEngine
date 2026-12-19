#include "pokemon_rpg/state/DamagePopup.h"

#include <format>
#include <utility>

namespace pokemon_rpg
{
using engine::Color;

namespace DamagePopup
{
namespace
{
    constexpr Color kStrongColor{255, 200, 40};  // gold
    constexpr Color kWeakColor{150, 180, 220};   // dull blue, light enough to be read on grass
    constexpr Color kImmuneColor{190, 190, 190}; // grey
}

HitPopup withEffectiveness(HitPopup popup, const HitFacts &facts)
{
    if (facts.effectiveness > 1.f)
    {
        popup.label = "Super effective!";
        popup.color = kStrongColor;
        popup.size = kStrongSize;
    }
    else if (facts.effectiveness < 1.f)
    {
        popup.label = "Not very effective";
        popup.color = kWeakColor;
        popup.size = kWeakSize;
    }
    return popup;
}

HitPopup withBorder(HitPopup popup, const HitFacts &)
{
    popup.edge = TextEdge::Border;
    return popup;
}

HitPopup withImmunity(HitPopup popup, const HitFacts &facts)
{
    if (facts.effectiveness <= 0.f)
    {
        popup.number.clear();
        popup.label = "No effect";
        popup.color = kImmuneColor;
    }
    return popup;
}

HitPopup of(const HitFacts &facts)
{
    HitPopup popup{.number = std::format("-{}", facts.amount)};
    for (const Decorator decorate : kDecorators)
        popup = decorate(std::move(popup), facts);
    return popup;
}
} // namespace DamagePopup

} // namespace pokemon_rpg
