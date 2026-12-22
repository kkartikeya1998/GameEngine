#pragma once

#include <optional>

#include "engine/resources/ResourceHandles.h"
#include "pokemon_rpg/state/SendOutNoticeRenderer.h"

namespace engine { class AssetDatabase; }
namespace engine { class InputManager; }
namespace engine { class RenderSystem; }

namespace pokemon_rpg
{
class GameSession;
struct GameConfig;

/// @file BattleHudRenderer.h
/// Draws what is seen of a running battle beside its world (battle_state BS06): BattleState::render calls it.

/// Submits a battle's area, HUD and transition to a RenderSystem, through the
/// renderers that draw each part (BattleAreaRenderer, HealthBarRenderer,
/// AimMarkerRenderer, OpponentListRenderer, SendOutNoticeRenderer,
/// BattleFadeRenderer). GameplayRenderer draws the world, the fighters and the
/// player's HUD, earlier in the same frame. Holds only references, so it has no
/// state of its own and is cheap to keep as a member.
class BattleHudRenderer
{
public:
    /// Every reference must outlive the renderer. BattleState passes what
    /// it was given: the AssetDatabase and InputManager are Application's, the
    /// GameConfig is PokemonGame's, and both outlive every state.
    BattleHudRenderer(const engine::AssetDatabase &assets, const engine::InputManager &input,
                      const GameConfig &config);

    /// Submits the running battle of `session`, in this order; nothing at all
    /// without one (BattleState may be a frame behind, D182):
    /// - its area: the line and fill on the ground, under the shadows; the
    ///   outside over the sprites, under the bars;
    /// - the combatants' health bars;
    /// - the aim marker, at the mouse through this frame's view;
    /// - the list of its opponents (its text only if `font` is valid);
    /// - how many of the player's team can still fight, if it has more than one (likewise);
    /// - `sentOut` if given, the line at a led team's or the player's next Pokemon (likewise);
    /// - the fade of a battle with a venue, over all of it and the player's HUD.
    /// The health bars, the aim marker, the list and the team wait for the battle's field:
    /// a battle with a venue shows none of them until its stage has entered (D152).
    /// Only reads the session. The view is the RenderSystem's, which GameplayRenderer
    /// has set for this frame: while the picture shakes (D191) it isn't quite
    /// GameSession::cameraView.
    void render(engine::RenderSystem &renderSystem, const GameSession &session, engine::FontHandle font,
                std::optional<SendOutNoticeRenderer::Notice> sentOut = std::nullopt) const;

private:
    const engine::AssetDatabase &assets_; // Application's: the list's species
    const engine::InputManager &input_;   // Application's: the mouse, for the aim marker
    const GameConfig &config_;            // PokemonGame's: area, bar, marker, list and HUD looks
};

} // namespace pokemon_rpg
