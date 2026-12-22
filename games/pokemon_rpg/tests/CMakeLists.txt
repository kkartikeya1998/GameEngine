# ---------------------------------------------------------------------------
# The RPG's tests. Added by games/pokemon_rpg/CMakeLists.txt when
# POKEMON_BUILD_TESTS is on; doctest is fetched by the root CMakeLists (D3).
#
# Adding a test: create games/pokemon_rpg/tests/<Unit>Tests.cpp and list it in
# pokemon_rpg_tests below. doctest_discover_tests registers every TEST_CASE
# with CTest, so no other CMake change is needed.
#
# Generate what a test needs at run time (TempFolder.h, from
# engine_test_support) or use checked-in fixtures under fixtures/
# (GAME_TEST_FIXTURES_DIR). Only ShippedContentTests.cpp reads the shipped
# assets (GAME_ASSETS_DIR), so a content change can't break any other test.
# ---------------------------------------------------------------------------

add_project_tests(pokemon_rpg_tests SOURCES
    InventoryRulesTests.cpp
    InventoryServiceTests.cpp
    ItemPickupTests.cpp
    MapTests.cpp
    TilesetTests.cpp
    MapRendererTests.cpp
    HealthBarTests.cpp
    AimMarkerTests.cpp
    BattleAreaTests.cpp
    BattleBoundsTests.cpp
    BattleFadeTests.cpp
    BattleStageTests.cpp
    BattleVenueTests.cpp
    PlayerHudTests.cpp
    OpponentListTests.cpp
    GameplayRendererTests.cpp
    BattleHudRendererTests.cpp
    MoveHitBoxRendererTests.cpp
    FeedbackPopupsTests.cpp
    LevelUpNoticeTests.cpp
    CameraShakeTests.cpp
    SendOutNoticeTests.cpp
    EvolutionAnimationTests.cpp
    TextWrapTests.cpp
    ActorActionTests.cpp
    ActorRulesTests.cpp
    LocomotionRulesTests.cpp
    MovementSystemTests.cpp
    MovementAnimationSystemTests.cpp
    VerticalMotionTests.cpp
    ElevationQueryTests.cpp
    FreeSpotTests.cpp
    PresenceTests.cpp
    SessionNavigationTests.cpp
    SpatialIndexTests.cpp
    VolumeTests.cpp
    SessionSpatialTests.cpp
    BodyRulesTests.cpp
    CollisionQueryTests.cpp
    InteractionSystemTests.cpp
    WarpSystemTests.cpp
    CreatureAISystemTests.cpp
    KeepClearSystemTests.cpp
    SwarmQueryTests.cpp
    SwarmSystemTests.cpp
    SceneParserTests.cpp
    SceneLibraryTests.cpp
    SessionContentTests.cpp
    ShippedContentTests.cpp
    RandomTests.cpp
    GameConfigTests.cpp
    PokemonGameTests.cpp
    UILayoutResolverTests.cpp
    GameSessionTests.cpp
    PlayerInputTests.cpp
    TeamBattleTests.cpp
    TeamFightTests.cpp
    SessionScheduleTests.cpp
    BattleAISystemTests.cpp
    AIMovesTests.cpp
    BattleDirectorTests.cpp
    DamageCalcTests.cpp
    ExperienceTests.cpp
    HealthServiceTests.cpp
    ProgressionServiceTests.cpp
    DropBounceTests.cpp
    CaptureServiceTests.cpp
    DropServiceTests.cpp
    PartyServiceTests.cpp
    SpeciesPictureTests.cpp
    TeamStateTests.cpp
    EvolutionServiceTests.cpp
    EvolutionTimelineTests.cpp
    MoveMotionSystemTests.cpp
    ProjectileSystemTests.cpp
    ThrownBallSystemTests.cpp
    BurstSystemTests.cpp
    ConeSystemTests.cpp
    HitShapeTests.cpp
    WaveSystemTests.cpp
    MoveEffectSystemTests.cpp
    CatchEffectTests.cpp
    FaintEffectTests.cpp
    HitFlashTests.cpp
    DamagePopupTests.cpp
    InteractionDirectorTests.cpp
    InteractionAssetMetadataTests.cpp
    StepRegistryTests.cpp
    ItemEffectRegistryTests.cpp
    ItemMetadataTests.cpp
    SpeciesTests.cpp
    MoveTests.cpp
    StateStackPresenterTests.cpp
    BattleStateTests.cpp
    GameAssetsTests.cpp
    ContentManifestLoaderTests.cpp
    LaunchOptionsTests.cpp
    GameComponentsTests.cpp
    SpriteDepthTests.cpp
    GameplayBindingsTests.cpp
    LIBS pokemon_rpg engine_test_support
)
# The shipped content, in games/pokemon_rpg/assets.
get_filename_component(rpg_dir "${CMAKE_CURRENT_SOURCE_DIR}" DIRECTORY)
target_compile_definitions(pokemon_rpg_tests PRIVATE
    GAME_TEST_FIXTURES_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/fixtures\"
    GAME_ASSETS_DIR=\"${rpg_dir}/assets\"
)
