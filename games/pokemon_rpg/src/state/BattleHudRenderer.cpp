#include "pokemon_rpg/state/BattleHudRenderer.h"

#include "engine/input/InputManager.h"
#include "engine/render/CameraView.h"
#include "engine/render/RenderSystem.h"
#include "pokemon_rpg/core/GameConfig.h"
#include "pokemon_rpg/session/GameSession.h"
#include "pokemon_rpg/state/AimMarkerRenderer.h"
#include "pokemon_rpg/state/BattleAreaRenderer.h"
#include "pokemon_rpg/state/BattleFadeRenderer.h"
#include "pokemon_rpg/state/HealthBarRenderer.h"
#include "pokemon_rpg/state/OpponentListRenderer.h"
#include "pokemon_rpg/state/PlayerHudRenderer.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::CameraView;
using engine::FontHandle;
using engine::InputManager;
using engine::Registry;
using engine::RenderSystem;
using engine::windowToWorld;

BattleHudRenderer::BattleHudRenderer(const AssetDatabase &assets, const InputManager &input, const GameConfig &config)
    : assets_(assets), input_(input), config_(config)
{
}

void BattleHudRenderer::render(RenderSystem &renderSystem, const GameSession &session, FontHandle font,
                               std::optional<SendOutNoticeRenderer::Notice> sentOut) const
{
    const BattleDirector &battles = session.battles();
    if (!battles.isRunning())
        return;
    const Registry &registry = session.world().registry(); // render only reads
    const CameraView view = renderSystem.cameraView(); // as the world is drawn, shaken or not (D191)

    // On the ground, its outside over the sprites (D139, D141).
    if (const std::optional<BattleArea> area = battles.area())
        BattleAreaRenderer::submit(renderSystem, *area, view, config_.battle.areaLook);

    // A battle with a venue begins before its field is there: until then, in
    // the first fade, the scene looks as it did before (D152).
    const bool fieldToCome = battles.phase() == BattlePhase::Intro && !battles.atVenue();
    if (!fieldToCome)
    {
        // On a layer above the sprites (B07).
        HealthBarRenderer::submit(renderSystem, registry, config_.battle.healthBar);
        // Through this frame's view, so it sits under the mouse even while the
        // camera moves or shakes; update's aim lags by that frame (D59) and never shakes.
        AimMarkerRenderer::submit(renderSystem, registry, session.player(),
                                  windowToWorld(input_.mousePosition(), input_.windowSize(), view),
                                  config_.battle.aimMarker);
        // Bottom right (D134).
        OpponentListRenderer::submit(renderSystem, registry, assets_, battles.opponents(), font, config_);
        // Beside the player's HUD (D231).
        const PartyService &party = session.party();
        PlayerHudRenderer::submitTeam(renderSystem, font, party.ableToFight(session.player()),
                                      party.size(session.player()), config_.playerHud);
    }
    // Top centre, the next of a led team (D157) or of the player's (D231).
    if (sentOut)
        SendOutNoticeRenderer::submit(renderSystem, font, *sentOut, config_.playerHud);

    // Last, over the world and the HUD (D152).
    BattleFadeRenderer::submit(renderSystem, battles.phase(), battles.phaseProgress());
}

} // namespace pokemon_rpg
