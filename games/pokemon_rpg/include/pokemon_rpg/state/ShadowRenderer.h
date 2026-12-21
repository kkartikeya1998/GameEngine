#pragma once
#include "engine/math/AABB.h"
#include "engine/math/Vec2.h"
#include "engine/render/RenderLayer.h"

namespace engine { class AssetDatabase; }
namespace engine { class Registry; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
struct ElevationComponent;
struct ShadowConfig;

// Draws the shadow of every entity with an elevation (docs/10_height H04, D87):
// for each one with ElevationComponent and PositionComponent, the frame
// GameConfig::shadow names, at its floor under it, as wide as its footprint,
// and smaller the higher it is above that floor. World pass: on the map's
// ground on RenderLayer::GroundDecoration, under every character; on a top on
// RenderLayer::Characters, between the box and the entity (SpriteDepth.h).
// An item that was just dropped, or thrown, has one too until it lies still
// (DropBounceComponent, D195; ThrownBallComponent), on the ground and as wide as its picture.
// The placement is a pure function so it can be tested without a renderer.
namespace ShadowRenderer
{
    // How large the shadow is drawn `height` world px above its floor: 1 on
    // the floor, linearly down to a half at `jumpHeight` (GameConfig::jump's
    // height, in world px), and a half above that.
    float shrink(float height, float jumpHeight);

    struct Placement
    {
        engine::Vec2f centre;  // world px: the footprint's centre, raised to the floor's z
        float width = 0.f;     // world px the shadow spans, shrink included
        engine::RenderLayer layer = engine::RenderLayer::GroundDecoration;
        float depth = 0.f;
    };

    // The shadow of an entity whose footprint is `footprint` (world px; a
    // footprint of no width is drawn `naturalWidth` wide) and whose elevation
    // is `elevation`. On the ground (a floor of depth -inf) its depth is the
    // footprint's centre y; on a top it is the floor's depth plus half of
    // kFloorDepthStep, so the entity (drawn at kFloorDepthStep or more in
    // front, SpriteDepth.h) covers it and the box doesn't.
    Placement place(const engine::AABB &footprint, const ElevationComponent &elevation, float naturalWidth,
                    float jumpHeight);

    // Submits every shadow, if `config` names one (SessionContent::load has
    // checked `assets` has it). The footprint is the collider's box, or a
    // point at the position without a collider; a faint's picture has its own (FaintEffect),
    // and no shadow while it is hidden. `jumpHeight` in world px.
    void submit(engine::RenderSystem &renderSystem, const engine::Registry &registry,
                const engine::AssetDatabase &assets, const ShadowConfig &config, float jumpHeight);
}

} // namespace pokemon_rpg
