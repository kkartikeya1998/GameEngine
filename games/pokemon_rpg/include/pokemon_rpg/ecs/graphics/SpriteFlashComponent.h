#pragma once

namespace pokemon_rpg
{
// How white an entity's sprite is drawn (docs/06_exp_evo ARCHITECTURE §4, D67):
// 0 its own colours, 1 a white silhouette. Runtime only: content can't name
// it. GameplayRenderer copies it into ResolvedSprite::flash; an entity without
// it is drawn plain.
struct SpriteFlashComponent
{
    float white = 0.f;
};

} // namespace pokemon_rpg
