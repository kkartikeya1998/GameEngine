#pragma once
#include <string_view>

// ---------------------------------------------------------------------------
// The RPG's archetype fields (beyond the engine's render/collision/animation).
// GameAssets::registerSections registers each with the AssetDatabase, which
// checks its value at load (link phase); the EntityFactory field builders in
// makeGameEntityFactory read them at spawn. Both use these names, so a field
// can't be built without being checked. The builders live in ecs/, which
// content/ may not include (ARCHITECTURE §3.2), hence this shared header.
// ---------------------------------------------------------------------------
namespace ArchetypeFields
{
    // An Interaction id -> InteractableComponent.
    inline constexpr std::string_view kInteraction = "interaction";
    // A PmdAnimation id -> AnimationComponent playing that PMD set's clips.
    inline constexpr std::string_view kPmdAnimation = "pmdAnimation";
}
