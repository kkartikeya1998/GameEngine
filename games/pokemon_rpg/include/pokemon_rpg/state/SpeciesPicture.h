#pragma once

#include <optional>
#include <string>

#include "engine/assets/metadata/AnimationSet.h"
#include "engine/math/Vec2.h"
#include "engine/render/ResolvedSprite.h"

namespace engine { class AssetDatabase; }

namespace pokemon_rpg
{
struct SessionContent;

// ---------------------------------------------------------------------------
// SpeciesPicture — a Pokemon that has no entity, as a still picture for a screen
// (wild_pokemon WP11): the first frame of its form's first clip, looking down.
// Drawn with RenderSystem::submit, anchored CenterBottom, in screen space.
// ---------------------------------------------------------------------------
namespace SpeciesPicture
{
    // Screen px per image px, the same for all that fit.
    inline constexpr float kScale = 1.5f;

    // The picture of `species` (an id) standing with its feet at `feet` (screen px).
    // Nothing if it has no form, or one without an animation.
    std::optional<engine::ResolvedSprite> of(const SessionContent &content, const engine::AssetDatabase &assets,
                                             const std::string &species, engine::Vec2f feet, float maxHeight);

    // As above from its parts. `feetOffset` is where the feet are from the bottom of
    // the frame, in image px, up if negative (SpriteDef::sortOffset). The scale is
    // smaller than kScale if the frame would rise more than `maxHeight` above the feet.
    engine::ResolvedSprite place(const engine::AnimationSet::Clip &clip, float feetOffset, engine::Vec2f feet,
                                 float maxHeight);
}

} // namespace pokemon_rpg
