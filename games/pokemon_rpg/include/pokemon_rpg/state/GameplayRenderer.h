#pragma once

#include <optional>

#include "engine/render/CameraView.h"
#include "engine/resources/ResourceHandles.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"
#include "pokemon_rpg/state/SendOutNoticeRenderer.h"

namespace engine { class AssetDatabase; }
namespace engine { class InputManager; }
namespace engine { class RenderSystem; }
namespace engine { class ResourceCache; }

namespace pokemon_rpg
{
class GameSession;
struct GameConfig;

/// @file GameplayRenderer.h
/// Draws one gameplay frame of a GameSession (R12): GameplayState::render calls it.

/// Submits a session's world and HUD to a RenderSystem, through the renderers
/// that draw each part (MapRenderer, BattleAreaRenderer, ShadowRenderer, HealthBarRenderer,
/// AimMarkerRenderer, PlayerHudRenderer, OpponentListRenderer, SendOutNoticeRenderer,
/// BattleFadeRenderer). Holds only references, so it has no
/// state of its own and is cheap to keep as a member.
class GameplayRenderer
{
public:
    /// Every reference must outlive the renderer. GameplayState passes its
    /// GameContext's: the ResourceCache, AssetDatabase and InputManager are
    /// Application's, the GameConfig is PokemonGame's, and both outlive every state.
    GameplayRenderer(engine::ResourceCache &resources, const engine::AssetDatabase &assets,
                     const engine::InputManager &input, const GameConfig &config);

    /// Submits one frame of `session`, in this order:
    /// - the camera view, from the session's camera entity, set on `renderSystem`
    ///   (no camera: the view is left as it is and every tile is submitted);
    /// - the map's tiles in that view plus one tile around it;
    /// - the running battle's area (BattleAreaRenderer): its line and fill on the
    ///   ground, under the shadows; its outside over the sprites, under the bars;
    /// - the shadow of every entity with an elevation (ShadowRenderer), if
    ///   GameConfig::shadow names one;
    /// - every sprite (SpriteAssetComponent, SpriteFrameComponent, PositionComponent),
    ///   bottom-centred at its position raised by its elevation's z, plus the
    ///   frame's offset times its scale, at its spriteDepth (with an elevation,
    ///   the one that puts it in front of its floor, SpriteDepth.h), white by
    ///   its SpriteFlashComponent if it has one; in Debug builds (ENGINE_DEBUG)
    ///   each one's collider footprint as a debug rect first, and the box's top
    ///   (the footprint raised by it) when it has a height;
    /// - the combatants' health bars;
    /// - the aim marker, at the mouse through this frame's view (during a battle);
    /// - every TextRenderComponent, only if `font` is valid;
    /// - the player HUD, with `levelUp` if given (its text only if `font` is valid);
    /// - the list of the running battle's opponents (its text likewise);
    /// - `sentOut` if given, the line at a led team's next Pokemon (likewise);
    /// - the fade of a battle with a venue (BattleFadeRenderer), over all of it.
    /// The health bars, the aim marker and the list wait for the battle's field:
    /// a battle with a venue shows none of them until its stage has entered (D152).
    /// Only reads the session. The texture cache may load the images it names.
    /// @return the camera view used (default-constructed without a camera).
    ///         GameplayState keeps it to turn the next update's mouse into the aim.
    engine::CameraView render(engine::RenderSystem &renderSystem, const GameSession &session,
                              engine::FontHandle font,
                              std::optional<PlayerHudRenderer::Notice> levelUp = std::nullopt,
                              std::optional<SendOutNoticeRenderer::Notice> sentOut = std::nullopt) const;

private:
    engine::ResourceCache &resources_;     // Application's: textures for the tiles
    const engine::AssetDatabase &assets_;  // Application's: the HUD's species, the shadow's sheet
    const engine::InputManager &input_;    // Application's: the mouse, for the aim marker
    const GameConfig &config_;             // PokemonGame's: tile size, jump height, shadow, bar, marker and HUD looks
};

} // namespace pokemon_rpg
