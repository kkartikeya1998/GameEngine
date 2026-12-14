#include "engine/ecs/EngineComponents.h"
#include <format>
#include "engine/assets/AssetDatabase.h"
#include "engine/ecs/components/CollisionComponent.h"
#include "engine/ecs/components/SpriteAssetComponent.h"
#include "engine/ecs/components/SpriteFrameComponent.h"
#include "engine/utility/Assert.h"

namespace
{
    // checkSprite made sure that the sheet exists.
    const Sheet &sheetOf(const SpriteDef &def, const AssetDatabase &assets)
    {
        const Sheet *sheet = assets.find<Sheet>(def.sheet);
        ENGINE_ASSERT_MSG(sheet != nullptr, "sprite definition spawned with another asset database");
        return *sheet;
    }

    // World pixels per image pixel of the sprite.
    float scaleOf(const SpriteDef &def, const AssetDatabase &assets)
    {
        return sheetOf(def, assets).scale * def.scale;
    }

    SpriteDef parseSprite(JsonReader &in)
    {
        SpriteDef def;
        def.sheet = in.required<std::string>("sheet");
        def.frame = in.required<std::string>("frame");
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
        const Sheet *sheet = check.require<Sheet>("sheet", def.sheet);
        if (sheet && !sheet->frames.contains(def.frame))
            check.errorAt("frame", std::format("sheet '{}' has no frame '{}'", def.sheet, def.frame));
    }

    void spawnSprite(const SpriteDef &def, SpawnContext &ctx)
    {
        const Sheet &sheet = sheetOf(def, ctx.assets());
        const float scale = scaleOf(def, ctx.assets());
        auto &asset = ctx.add<SpriteAssetComponent>(def.sheet + "/" + def.frame, def.layer, scale);
        asset.sortOffset = def.sortOffset * scale;
        ctx.add<SpriteFrameComponent>(def.frame, sheet.imagePath, sheet.frames.at(def.frame), sheet.pixelsPerTile);
    }

    ColliderDef parseCollider(JsonReader &in)
    {
        ColliderDef def;
        def.offset = in.vec2("offset", def.offset);
        def.size = in.vec2("size");
        def.solid = in.optional("solid", def.solid);
        def.unit = in.oneOf<ColliderDef::Unit>(
            "unit", {{"pixels", ColliderDef::Unit::Pixels}, {"tiles", ColliderDef::Unit::Tiles}}, def.unit);
        return def;
    }

    void checkCollider(const ColliderDef &def, ComponentCheck &check)
    {
        // A zero-size solid box blocks at one point. Leave the collider out instead.
        if (!(def.size.x > 0.f && def.size.y > 0.f))
            check.errorAt("size", "width and height must be > 0");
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
            scale = scaleOf(*sprite, ctx.assets());
        }
        ctx.add<CollisionComponent>(def.offset.x * scale, def.offset.y * scale, def.size.x * scale,
                                    def.size.y * scale, def.solid);
    }
}

void registerEngineComponents(ComponentRegistry &components)
{
    components.add<SpriteDef>("sprite", parseSprite, checkSprite, spawnSprite);
    components.add<ColliderDef>("collider", parseCollider, checkCollider, spawnCollider);
}
