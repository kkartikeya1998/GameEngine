#pragma once

namespace pokemon_rpg
{
// How white an entity's sprite is drawn (docs/06_exp_evo ARCHITECTURE §4, D67):
// 0 its own colours, 1 a white silhouette. Runtime only: content can't name
// it. GameplayRenderer draws the larger of it and HitFlash (the flash of a hit, which
// needs no component); an entity with neither is drawn plain.
struct SpriteFlashComponent
{
    float white = 0.f;
};

} // namespace pokemon_rpg
