#include "engine/ecs/EngineComponents.h"
#include <algorithm>
#include <format>
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/components/AnimationComponent.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/utility/Assert.h"

namespace engine
{
namespace
{
    // An asset that the component's check found.
    template <typename TMetadata>
    const TMetadata &checked(const std::string &id, const AssetDatabase &assets)
    {
        const TMetadata *found = assets.find<TMetadata>(id);
        ENGINE_ASSERT_MSG(found != nullptr, "component definition spawned with another asset database");
        return *found;
    }

    // World pixels per image pixel of the entity's sprite.
    float scaleOf(const SpriteDef &sprite, const SpawnContext &ctx)
    {
        const AnimationDef *animation = ctx.def<AnimationDef>();
        return sprite.scale * (animation ? checked<AnimationSet>(animation->set, ctx.assets()).scale
                                         : checked<Sheet>(sprite.sheet, ctx.assets()).scale);
    }

    SpriteDef parseSprite(JsonReader &in)
    {
        SpriteDef def;
        const std::vector<std::string> keys = in.keys();
        if (std::ranges::any_of(keys, [](const std::string &key) { return key == "sheet" || key == "frame"; }))
        {
            def.sheet = in.required<std::string>("sheet");
            def.frame = in.required<std::string>("frame");
        }
        def.scale = in.optional("scale", def.scale);
        // The layers of things in the world. ScreenOverlay and UI aren't for entities.
        def.layer = in.oneOf<RenderLayer>("layer",
                                          {{"background", RenderLayer::Background},
                                           {"terrain", RenderLayer::Terrain},
                                           {"groundDecoration", RenderLayer::GroundDecoration},
                                           {"characters", RenderLayer::Characters},
                                           {"projectiles", RenderLayer::Projectiles},
                                           {"foregroundEffects", RenderLayer::ForegroundEffects}},
                                          def.layer);
        def.sortOffset = in.optional("sortOffset", def.sortOffset);
        return def;
    }

    void checkSprite(const SpriteDef &def, ComponentCheck &check)
    {
        if (!(def.scale > 0.f))
            check.errorAt("scale", "must be > 0");
        if (def.sheet.empty())
        {
            check.requireComponent("animation", "needs \"sheet\" and \"frame\", or an \"animation\" component");
            return;
        }
        const Sheet *sheet = check.require<Sheet>("sheet", def.sheet);
        if (sheet && !sheet->frames.contains(def.frame))
            check.errorAt("frame", std::format("sheet '{}' has no frame '{}'", def.sheet, def.frame));
    }

    void spawnSprite(const SpriteDef &def, SpawnContext &ctx)
    {
        const AnimationDef *animation = ctx.def<AnimationDef>();
        const float scale = scaleOf(def, ctx);
        auto &asset = ctx.add<SpriteAssetComponent>(animation ? animation->set : def.sheet + "/" + def.frame,
                                                    def.layer, scale);
        asset.sortOffset = def.sortOffset * scale;
        if (animation)
        {
            // What AnimationSystem writes for the first frame, so the entity
            // looks right before its first update.
            const AnimationSet::Clip &clip =
                checked<AnimationSet>(animation->set, ctx.assets()).clips.at(animation->initial);
            ctx.add<SpriteFrameComponent>(animation->initial, clip.imagePath, clip.frameRect(Direction::DOWN, 0),
                                          clip.frameSize.x)
                .offset = clip.offsetOf(0);
        }
        else
        {
            const Sheet &sheet = checked<Sheet>(def.sheet, ctx.assets());
            ctx.add<SpriteFrameComponent>(def.frame, sheet.imagePath, sheet.frames.at(def.frame), sheet.pixelsPerTile);
        }
    }

    AnimationDef parseAnimation(JsonReader &in)
    {
        AnimationDef def;
        def.set = in.required<std::string>("set");
        def.initial = in.required<std::string>("initial");
        return def;
    }

    void checkAnimation(const AnimationDef &def, ComponentCheck &check)
    {
        const AnimationSet *set = check.require<AnimationSet>("set", def.set);
        if (set && !set->clips.contains(def.initial))
            check.errorAt("initial", std::format("animation set '{}' has no clip '{}'", def.set, def.initial));
        check.requireComponent("sprite", "needs a \"sprite\" to draw with; {} is enough");
    }

    void spawnAnimation(const AnimationDef &def, SpawnContext &ctx)
    {
        ctx.add<AnimationComponent>(def.initial).clipSet = def.set;
    }

    ColliderDef parseCollider(JsonReader &in)
    {
        ColliderDef def;
        const std::vector<float> offset = in.numbers("offset", 2, 3, std::vector<float>{0.f, 0.f});
        const std::vector<float> size = in.numbers("size", 2, 3);
        if (offset.size() >= 2)
            def.offset = {offset[0], offset[1]};
        if (offset.size() == 3)
            def.offsetZ = offset[2];
        if (size.size() >= 2)
            def.size = {size[0], size[1]};
        if (size.size() == 3)
            def.sizeZ = size[2];
        def.solid = in.optional("solid", def.solid);
        def.unit = in.oneOf<ColliderDef::Unit>(
            "unit", {{"pixels", ColliderDef::Unit::Pixels}, {"tiles", ColliderDef::Unit::Tiles}}, def.unit);
        return def;
    }

    void checkCollider(const ColliderDef &def, ComponentCheck &check)
    {
        // A zero-size solid box blocks at one point. Leave the collider out instead.
        if (!(def.size.x > 0.f && def.size.y > 0.f))
            check.errorAt("size", "width and depth must be > 0");
        if (!(def.sizeZ > 0.f))
            check.errorAt("size", "height must be > 0; leave it out for a box with no top");
        if (def.unit == ColliderDef::Unit::Pixels)
            check.requireComponent("sprite", "a size in pixels needs a sprite; use \"unit\": \"tiles\" without one");
    }

    void spawnCollider(const ColliderDef &def, SpawnContext &ctx)
    {
        float scale = static_cast<float>(ctx.assets().tileSize());
        if (def.unit == ColliderDef::Unit::Pixels)
        {
            const SpriteDef *sprite = ctx.def<SpriteDef>();
            ENGINE_ASSERT_MSG(sprite != nullptr, "checkCollider requires a sprite for pixel sizes");
            scale = scaleOf(*sprite, ctx);
        }
        auto &box = ctx.add<CollisionComponent>(def.offset.x * scale, def.offset.y * scale, def.size.x * scale,
                                                def.size.y * scale, def.solid);
        box.offsetZ = def.offsetZ * scale;
        box.sizeZ = def.sizeZ * scale; // unbounded stays unbounded
    }
}

void registerEngineComponents(ComponentRegistry &components)
{
    components.add<SpriteDef>("sprite", parseSprite, checkSprite, spawnSprite);
    components.add<AnimationDef>("animation", parseAnimation, checkAnimation, spawnAnimation);
    components.add<ColliderDef>("collider", parseCollider, checkCollider, spawnCollider);
}

} // namespace engine
