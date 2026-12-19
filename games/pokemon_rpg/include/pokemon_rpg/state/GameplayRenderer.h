#pragma once

#include <optional>

#include "engine/render/CameraView.h"
#include "engine/resources/ResourceHandles.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"

namespace engine { class AssetDatabase; }
namespace engine { class RenderSystem; }
namespace engine { class ResourceCache; }

namespace pokemon_rpg
{
class GameSession;
struct GameConfig;

/// @file GameplayRenderer.h
/// Draws one gameplay frame of a GameSession (R12): GameplayState::render calls it.

/// Submits a session's world and HUD to a RenderSystem, through the renderers
/// that draw each part (MapRenderer, ShadowRenderer, WaveRenderer, PlayerHudRenderer).
/// What a running battle adds is BattleHudRenderer's. Holds only references, so it has
/// no state of its own and is cheap to keep as a member.
class GameplayRenderer
{
public:
    /// Every reference must outlive the renderer. GameplayState passes its
    /// GameContext's: the ResourceCache and AssetDatabase are Application's,
    /// the GameConfig is PokemonGame's, and both outlive every state.
    GameplayRenderer(engine::ResourceCache &resources, const engine::AssetDatabase &assets,
                     const GameConfig &config);

    /// Submits one frame of `session`, in this order:
    /// - the camera view, GameSession::cameraView moved by `shake` (CameraShake,
    ///   world px) but not past the map's edge, set on `renderSystem`
    ///   (no camera: the view is left as it is and every tile is submitted);
    /// - the map's tiles in that view plus one tile around it;
    /// - the shadow of every entity with an elevation (ShadowRenderer), if
    ///   GameConfig::shadow names one;
    /// - every sprite (SpriteAssetComponent, SpriteFrameComponent, PositionComponent),
    ///   bottom-centred at its position raised by its elevation's z, plus the
    ///   frame's offset times its scale, at its spriteDepth (with an elevation,
    ///   the one that puts it in front of its floor, SpriteDepth.h), white by
    ///   its SpriteFlashComponent or for a moment after a hit (HitFlash),
    ///   whichever is more; in Debug builds (ENGINE_DEBUG)
    ///   each one's collider footprint as a debug rect first, and the box's top
    ///   (the footprint raised by it) when it has a height;
    /// - every wave without art, and in Debug builds the boxes the moves hit with;
    /// - every TextRenderComponent, only if `font` is valid: centred over its
    ///   position if it says so (TextPlacement.h), with its shadow just before it
    ///   or its border, 1 px and as transparent as the text;
    /// - the player HUD, with `levelUp` if given (its text only if `font` is valid).
    /// Only reads the session. The texture cache may load the images it names.
    /// @return the camera view used (default-constructed without a camera).
    engine::CameraView render(engine::RenderSystem &renderSystem, const GameSession &session,
                              engine::FontHandle font,
                              std::optional<PlayerHudRenderer::Notice> levelUp = std::nullopt,
                              engine::Vec2f shake = {}) const;

private:
    engine::ResourceCache &resources_;     // Application's: textures for the tiles
    const engine::AssetDatabase &assets_;  // Application's: the HUD's species, the shadow's sheet
    const GameConfig &config_;             // PokemonGame's: tile size, jump height, hit flash, shadow, bar and HUD looks
};

} // namespace pokemon_rpg
