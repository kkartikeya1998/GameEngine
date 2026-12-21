#include "pokemon_rpg/app/PokemonGame.h"

#include <format>

#include "engine/assets/FileSystemAssetResolver.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/ecs/EngineComponents.h"
#include "engine/logging/Logger.h"
#include "engine/state/IGameState.h"
#include "pokemon_rpg/content/ContentManifestLoader.h"
#include "pokemon_rpg/content/GameAssets.h"
#include "pokemon_rpg/core/GameContext.h"
#include "pokemon_rpg/ecs/GameComponents.h"
#include "pokemon_rpg/state/StateFactory.h"

namespace pokemon_rpg
{
using engine::AssetDatabase;
using engine::EngineConfig;
using engine::EngineServices;
using engine::FileSystemAssetResolver;
using engine::FrameTime;
using engine::IGameState;
using engine::JsonMetadataSource;
using engine::registerEngineComponents;

PokemonGame::PokemonGame(std::filesystem::path assetRoot)
    : assetRoot_(std::move(assetRoot)),
      content_(ContentManifestLoader::load(FileSystemAssetResolver(assetRoot_))),
      random_(config_.seed)
{
    config_.battle.healthBar = content_.healthBar; // the bars' look is content (game.json)
    config_.battle.aimMarker = content_.aimMarker; // so is the aim marker's (D59)
    config_.battle.attackBuffer = content_.battle.attackBuffer; // and how long a refused attack press is kept (D99)
    config_.battle.hurtTime = content_.battle.hurtTime;         // and how long a hit stops its target (D101)
    config_.battle.faintBlink = content_.battle.faintBlink;     // and how fast a beaten opponent blinks (D176)
    config_.battle.hitFlash = content_.battle.hitFlash;         // and how long a hit's white flash is (D190)
    config_.battle.attackers = content_.battle.attackers;       // and how several opponents share the fight (D129)
    config_.battle.circle = content_.battle.circle;
    config_.battle.reserveCircle = content_.battle.reserveCircle;
    config_.battle.rest = content_.battle.rest;                 // and how long one rests after its move (D173)
    config_.battle.slotWeights = content_.battle.slotWeights;   // and how often it goes for the move in each slot (D175)
    config_.battle.aimAheadLevel = content_.battle.aimAheadLevel; // and from what level they aim ahead (D170)
    config_.battle.areaMargin = content_.battle.areaMargin;     // and the battle area's size (D139)
    config_.battle.fade = content_.battle.fade;                 // and the times of a battle with a venue (D152)
    config_.battle.sendOut = content_.battle.sendOut;
    config_.battle.ending = content_.battle.ending;             // and how long one goes on after the last faint (D186)
    config_.battle.areaLook = content_.battleArea;              // and its look (D140)
    config_.experience = content_.experience;      // and the pace of levelling (D68)
    config_.playerHud = content_.playerHud;        // and the player HUD's look (E06)
    config_.opponentList = content_.opponentList;  // and the opponents' list's (D134)
    config_.evolution = content_.evolution;        // and the evolution animation's timing (E08)
    config_.cameraShake = content_.cameraShake;    // and the shake when the player is hit (D191)
    config_.jump = content_.jump;                  // and the jump's arc (docs/10_height, D82)
    config_.shadow = content_.shadow;              // and the shadow's frame (D87)
    config_.flight = content_.flight;              // and the flyers' hover (D111)
    config_.teamDrops = content_.teamDrops;        // and what a team's members drop (D187)
    config_.dropBounce = content_.dropBounce;      // and how a drop bounces (D195)
    config_.capture = content_.capture;            // and the ball the player throws (D227)
    registerEngineComponents(components_);
    registerGameComponents(components_, random_, content_.movement);
    LOG_INFO(std::format("PokemonGame: asset root {}, random seed {}", assetRoot_.generic_string(), config_.seed));
}

EngineConfig PokemonGame::config() const
{
    EngineConfig config;
    config.windowTitle = config_.windowTitle;
    config.windowWidth = config_.resolutionWidth;
    config.windowHeight = config_.resolutionHeight;
    config.frameRateLimit = config_.frameRateLimit;
    config.tileSize = static_cast<int>(config_.tileSize);
    config.assetRoot = assetRoot_;
    return config;
}

void PokemonGame::registerAssets(AssetDatabase &assets)
{
    GameAssets::registerAndLoad(assets, assetRoot_);
}

void PokemonGame::onFrameEnd(const FrameTime &)
{
    events_.dispatch();
}

std::unique_ptr<IGameState> PokemonGame::createInitialState(EngineServices engine)
{
    // Every scene now, not when it is entered: a bad one must fail the start.
    sessionContent_.emplace(
        SessionContent::load(assetRoot_, content_, JsonMetadataSource{}, components_, engine.assets));
    return StateFactory::makeGameplay(GameContext{engine, events_, config_, random_, content_, *sessionContent_});
}

} // namespace pokemon_rpg
