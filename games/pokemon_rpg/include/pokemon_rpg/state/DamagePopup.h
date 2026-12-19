#pragma once
#include <array>
#include <string>

#include "engine/render/Color.h"
#include "pokemon_rpg/ecs/graphics/TextRenderComponent.h"

namespace pokemon_rpg
{
/// What pops up above a hit combatant (B08): a number, and a line below it that
/// says why the move did much or little. A popup starts as the plain number, and
/// each decorator in kDecorators adds what it knows (effect_improvements EI04,
/// D192). They are functions by value, not a chain of classes: a popup is a few
/// values, made once. Pure, so it can be tested without a session.
namespace DamagePopup
{
    /// Character sizes, in px.
    inline constexpr unsigned int kPlainSize = 16;
    inline constexpr unsigned int kStrongSize = 22;
    inline constexpr unsigned int kWeakSize = 13;
    inline constexpr unsigned int kLabelSize = 13;

    /// What is known of the hit.
    struct HitFacts
    {
        int amount = 0;
        float effectiveness = 1.f; ///< CombatantDamaged::effectiveness: > 1 super effective, < 1 not very, 0 no effect
    };

    /// What is shown of it. An empty text isn't shown.
    struct HitPopup
    {
        std::string number;
        std::string label = {};                     ///< the line below the number, kLabelSize
        engine::Color color = engine::Color::White; ///< of both
        unsigned int size = kPlainSize;             ///< the number's
        TextEdge edge = TextEdge::Shadow;           ///< of both
    };

    /// Takes a popup and gives back one with what it knows added.
    using Decorator = HitPopup (*)(HitPopup, const HitFacts &);

    /// Super effective: larger, gold, and says so. Not very effective: smaller, dull blue, and says so.
    HitPopup withEffectiveness(HitPopup popup, const HitFacts &facts);
    /// A dark border of 1 px around both texts, in place of the shadow other popups have.
    HitPopup withBorder(HitPopup popup, const HitFacts &facts);
    /// A hit without effect has no number, only "No effect", grey.
    HitPopup withImmunity(HitPopup popup, const HitFacts &facts);

    /// Applied in this order. A new rule is one function and one entry here;
    /// immunity stays last, as it clears the number.
    inline constexpr std::array<Decorator, 3> kDecorators{&withEffectiveness, &withBorder, &withImmunity};

    /// The plain number, "-12" in white, with every decorator applied.
    HitPopup of(const HitFacts &facts);
}

} // namespace pokemon_rpg
