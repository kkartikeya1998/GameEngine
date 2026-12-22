# ---------------------------------------------------------------------------
# pokemon_rpg — the creature-collecting RPG built on the engine (restructure
# R03, D71). Added by the root CMakeLists.txt, after the engine and the checks.
#
#   pokemon_rpg        static library (include/pokemon_rpg/<layer>, src/<layer>),
#                      so the tests can link it
#   PokemonRPG         the exe (app/main.cpp), built into the build root
#   pokemon_rpg_tests  tests/, when POKEMON_BUILD_TESTS is on
#
# Its content is here too: assets/ (shipped, copied next to the exe), maps/
# (the Tiled sources of assets/scenes) and scripts/ (the offline importers).
# At runtime it comes from the asset root (LaunchOptions, D10): game.json and
# the files found by folder (D42); nothing depends on the source tree.
# ---------------------------------------------------------------------------
add_library(pokemon_rpg STATIC
    src/world/Map.cpp
    src/world/SpatialIndex.cpp

    src/ecs/GameComponents.cpp
    src/ecs/actor/ActorAction.cpp
    src/ecs/actor/ActorRules.cpp
    src/ecs/movement/LocomotionRules.cpp
    src/ecs/movement/MovementSystem.cpp
    src/ecs/movement/FreeSpot.cpp
    src/ecs/movement/VerticalMotion.cpp
    src/ecs/battle/BattleAISystem.cpp
    src/ecs/battle/MoveMotionSystem.cpp
    src/ecs/battle/ProjectileSystem.cpp
    src/ecs/battle/BurstSystem.cpp
    src/ecs/battle/ConeSystem.cpp
    src/ecs/battle/HitShape.cpp
    src/ecs/battle/MovePath.cpp
    src/ecs/battle/WaveSystem.cpp
    src/ecs/animation/FloatingTextSystem.cpp
    src/ecs/animation/MovementAnimationSystem.cpp
    src/ecs/graphics/MoveEffectSystem.cpp
    src/ecs/graphics/OneShotEffect.cpp
    src/ecs/graphics/CatchEffect.cpp
    src/ecs/graphics/FaintEffect.cpp
    src/ecs/graphics/Picture.cpp
    src/ecs/graphics/HitFlash.cpp
    src/ecs/npc/CreatureAISystem.cpp
    src/ecs/npc/KeepClearSystem.cpp
    src/ecs/npc/SwarmQuery.cpp
    src/ecs/npc/SwarmSystem.cpp
    src/ecs/presence/Presence.cpp
    src/session/BattleAftermath.cpp
    src/session/BattleStage.cpp
    src/session/GameSession.cpp
    src/session/PlayerInput.cpp
    src/session/SceneLibrary.cpp
    src/session/SceneParser.cpp
    src/session/SceneSpawner.cpp
    src/session/SessionContent.cpp
    src/session/SessionNavigation.cpp
    src/session/SessionSpatial.cpp
    src/session/SessionSchedule.cpp
    src/ecs/battle/CreatureRecord.cpp
    src/ecs/player/PlayerCarryOver.cpp
    src/ecs/capture/ThrownBallSystem.cpp
    src/ecs/collision/BodyRules.cpp
    src/ecs/collision/CollisionQuery.cpp
    src/ecs/inventory/InventoryRules.cpp
    src/ecs/interaction/DropBounce.cpp
    src/ecs/interaction/ItemPickup.cpp
    src/ecs/interaction/WarpSystem.cpp
    src/ecs/interaction/InteractionSystem.cpp
    src/domain/inventory/InventoryService.cpp
    src/domain/battle/AIMoves.cpp
    src/domain/battle/BattleDirector.cpp
    src/domain/battle/DamageCalc.cpp
    src/domain/capture/CaptureService.cpp
    src/domain/health/HealthService.cpp
    src/domain/party/PartyService.cpp
    src/domain/progression/EvolutionService.cpp
    src/domain/progression/EvolutionTimeline.cpp
    src/domain/progression/ProgressionService.cpp
    src/domain/battle/MoveRunner.cpp
    src/domain/interaction/InteractionDirector.cpp
    src/domain/interaction/StepHandlers.cpp
    src/domain/items/DropService.cpp
    src/domain/items/ItemEffectHandlers.cpp

    src/state/GameplayState.cpp
    src/state/ExplorationState.cpp
    src/state/BattleState.cpp
    src/state/GameplayRenderer.cpp
    src/state/BattleHudRenderer.cpp
    src/state/FeedbackPopups.cpp
    src/state/LevelUpNotice.cpp
    src/state/CameraShake.cpp
    src/state/SendOutNotice.cpp
    src/state/GameplayBindings.cpp
    src/state/MapRenderer.cpp
    src/state/HealthBarRenderer.cpp
    src/state/AimMarkerRenderer.cpp
    src/state/WaveRenderer.cpp
    src/state/MoveHitBoxRenderer.cpp
    src/state/BattleAreaRenderer.cpp
    src/state/BattleFadeRenderer.cpp
    src/state/ShadowRenderer.cpp
    src/state/HudBar.cpp
    src/state/PlayerHudRenderer.cpp
    src/state/OpponentListRenderer.cpp
    src/state/SendOutNoticeRenderer.cpp
    src/state/EvolutionAnimation.cpp
    src/state/EvolutionState.cpp
    src/state/DamagePopup.cpp
    src/state/PauseState.cpp
    src/state/PlayerMenus.cpp
    src/state/InventoryState.cpp
    src/state/SpeciesPicture.cpp
    src/state/TeamState.cpp
    src/state/ChoiceState.cpp
    src/state/DialogueState.cpp
    src/state/StateFactory.cpp
    src/state/StateStackPresenter.cpp
    src/state/UiContext.cpp

    src/ui/UISystem.cpp

    src/content/metadata/InteractionAssetMetadata.cpp
    src/content/metadata/StepRegistry.cpp
    src/content/metadata/Tileset.cpp
    src/content/metadata/ItemEffects.cpp
    src/content/metadata/ItemMetadata.cpp
    src/content/metadata/MoveMetadata.cpp
    src/content/metadata/MoveMotions.cpp
    src/content/metadata/Species.cpp
    src/content/metadata/TypeInfo.cpp
    src/content/GameAssets.cpp
    src/content/ContentManifestLoader.cpp

    src/app/PokemonGame.cpp
    src/app/LaunchOptions.cpp
    )

target_include_directories(pokemon_rpg PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(pokemon_rpg PUBLIC engine SFML::Graphics SFML::Window SFML::System)
add_dependencies(pokemon_rpg check_engine_boundary check_layers)

add_executable(PokemonRPG
    app/main.cpp
)

target_link_libraries(PokemonRPG PRIVATE pokemon_rpg)

# In the build root, as before the move: <build>/PokemonRPG.exe, with its
# assets/ next to it.
set_target_properties(PokemonRPG PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# assets/ is copied next to the exe on every build (about 9 MB), so content
# edits need no reconfigure. The exe reads <exe dir>/assets by default (D10).
# CLEAN: files are found by folder (D42), so one that was deleted or renamed
# in assets/ would otherwise still be loaded.
copy_assets_next_to(PokemonRPG ${CMAKE_CURRENT_SOURCE_DIR}/assets TARGET copy_assets CLEAN)

if(POKEMON_BUILD_TESTS)
    add_subdirectory(tests)
endif()
