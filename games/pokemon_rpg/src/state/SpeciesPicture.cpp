#include "pokemon_rpg/state/SpeciesPicture.h"

#include <algorithm>

#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/ecs/components/DirectionComponent.h"
#include "pokemon_rpg/session/SessionContent.h"

namespace pokemon_rpg
{
using engine::AnimationDef;
using engine::AnimationSet;
using engine::AssetDatabase;
using engine::Direction;
using engine::ResolvedSprite;
using engine::SpriteDef;
using engine::Vec2f;

ResolvedSprite SpeciesPicture::place(const AnimationSet::Clip &clip, float feetOffset, Vec2f feet, float maxHeight)
{
    const Vec2f offset = clip.offsetOf(0);
    const float aboveFeet = static_cast<float>(clip.frameSize.y) + feetOffset - offset.y;
    const float scale = aboveFeet > 0.f ? std::min(kScale, maxHeight / aboveFeet) : kScale;
    return ResolvedSprite{clip.imagePath, clip.frameRect(Direction::DOWN, 0), clip.frameSize.x, scale,
                          feet.x + offset.x * scale, feet.y + (offset.y - feetOffset) * scale};
}

std::optional<ResolvedSprite> SpeciesPicture::of(const SessionContent &content, const AssetDatabase &assets,
                                                 const std::string &species, Vec2f feet, float maxHeight)
{
    const auto form = content.forms.find(species);
    if (form == content.forms.end())
        return std::nullopt;
    const auto *animation = form->second.find<AnimationDef>();
    const auto *set = animation ? assets.find<AnimationSet>(animation->set) : nullptr;
    if (!set)
        return std::nullopt;
    const auto clip = set->clips.find(animation->initial);
    if (clip == set->clips.end())
        return std::nullopt;
    const auto *sprite = form->second.find<SpriteDef>();
    return place(clip->second, sprite ? sprite->sortOffset : 0.f, feet, maxHeight);
}

} // namespace pokemon_rpg
