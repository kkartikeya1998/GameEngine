#pragma once
#include <string>
#include "pokemon_rpg/ui/UILayout.h"

namespace pokemon_rpg
{
// Plain data for a dialogue box
struct DialogueBoxData {
    std::string speaker; // empty if unused
    std::string text;
    UILayout layout; // resolved to a UIRect at render time by UILayoutResolver
};

} // namespace pokemon_rpg
