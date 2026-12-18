#pragma once
#include <optional>
#include <string>

#include "engine/ecs/EntityID.h"
#include "engine/math/Vec2.h"
#include "engine/render/RenderLayer.h"
#include "pokemon_rpg/ecs/graphics/EffectPoseComponent.h"

namespace engine { class AnimationSystem; class AssetDatabase; class Registry; }

namespace pokemon_rpg
{
// ---------------------------------------------------------------------------
// OneShotEffect — an entity that plays a clip once and is then gone: a sprite
// with a LifetimeComponent as long as the clip. It has no collider, so it is in
// nobody's way and can't be hit, and it belongs to nobody: what made it may be
// gone before it. A map change clears it with the registry.
// ---------------------------------------------------------------------------

// Marks such an entity.
struct OneShotComponent
{
};

namespace OneShotEffect
{
    // What is played where: `clip` of the animation set `set`, its pivot at `position`.
    struct Spec
    {
        std::string set;
        std::string clip;
        engine::Vec2f position{0.f, 0.f};
        engine::RenderLayer layer = engine::RenderLayer::Projectiles; // over the characters, under the bars
        float sortOffset = 0.f;
        std::optional<EffectPoseComponent> pose{}; // none: upright, on its position
    };

    // Its first frame is set at once, so it can be drawn before AnimationSystem
    // runs. NullEntity, and nothing is made, if the set has no such clip.
    engine::EntityID spawn(engine::Registry &registry, const engine::AssetDatabase &assets, const Spec &spec);

    // Plays every one-shot on by `dt` and destroys those that are over, and touches
    // nothing else: for a frozen world (GameSession::playOutEffects). While the
    // session ticks, LifetimeSystem and AnimationSystem do it.
    void advance(engine::Registry &registry, engine::AnimationSystem &animation, float dt);
}

// The middle of an entity's body where it is drawn, for an effect on it: the
// middle of its footprint, raised by its z and half its height (nothing for a
// body without a height). None without a position.
std::optional<engine::Vec2f> bodyMiddle(const engine::Registry &registry, engine::EntityID id);

} // namespace pokemon_rpg
