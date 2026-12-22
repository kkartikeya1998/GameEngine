# ---------------------------------------------------------------------------
# The engine's tests (restructure R02). Added by engine/CMakeLists.txt when
# ENGINE_BUILD_TESTS is on. Needs doctest and doctest.cmake from the root
# CMakeLists, and the helpers of cmake/ProjectHelpers.cmake.
#
# Adding a test: create engine/tests/<Unit>Tests.cpp and list it in
# engine_tests below. doctest_discover_tests registers every TEST_CASE with
# CTest, so no other CMake change is needed. Generate the files a test needs at
# run time with TempFolder (support/TempFolder.h).
# ---------------------------------------------------------------------------

# Helpers for tests of the engine and of the games built on it (and QuietSfml.cpp,
# which silences SFML's messages about images that don't exist): TempFolder and
# HeadlessRenderer (a backend without a window, for Application). Included as
# "TempFolder.h", "HeadlessRenderer.h".
add_library(engine_test_support INTERFACE)
target_include_directories(engine_test_support INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/support)
target_sources(engine_test_support INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/support/QuietSfml.cpp)

add_project_tests(engine_tests SOURCES
    RegistryTests.cpp
    ComponentPoolTests.cpp
    StateMachineTests.cpp
    EventBusTests.cpp
    GameClockTests.cpp
    ResultTests.cpp
    AnimationSystemTests.cpp
    RenderSystemTests.cpp
    ResourceCacheTests.cpp
    Vec2Tests.cpp
    RectTests.cpp
    SystemSchedulerTests.cpp
    AssetDatabaseTests.cpp
    JsonReaderTests.cpp
    ComponentRegistryTests.cpp
    AssetFilesTests.cpp
    PrefabLibraryTests.cpp
    SheetTests.cpp
    AnimationSetTests.cpp
    EngineComponentsTests.cpp
    FileSystemAssetResolverTests.cpp
    InputManagerTests.cpp
    KeyBindingsTests.cpp
    SfmlInputTests.cpp
    SortKeyTests.cpp
    CullingTests.cpp
    CameraViewTests.cpp
    LifetimeTokenTests.cpp
    SubscriptionSetTests.cpp
    RandomTests.cpp
    TypeDispatcherTests.cpp
    ApplicationTests.cpp
    VolumeTests.cpp
    BoxesTests.cpp
    SweepTests.cpp
    SlideTests.cpp
    ShapesTests.cpp
    BallisticsTests.cpp
    SpatialIndexTests.cpp
    LIBS engine engine_test_support
)
# White-box: SfmlInputTests checks the engine-private SFML key/event mapping (D35).
target_include_directories(engine_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)

# Death test (D37): Registry::add on a dead id must abort through ENGINE_ASSERT.
# ENGINE_ASSERT has no handler hook, so this is its own executable and ctest
# entry: it passes only if the assertion message is printed, and fails if the
# program reports that add returned. Not a doctest case, so ctest's total is
# engine_tests --count + game_tests --count + flappy_tests --count + 1.
add_executable(registry_death_test RegistryDeathTest.cpp)
target_link_libraries(registry_death_test PRIVATE engine)
project_warnings(registry_death_test)
project_static_runtime(registry_death_test)
add_test(NAME "registry_death_test: add on a dead id asserts" COMMAND registry_death_test)
set_tests_properties("registry_death_test: add on a dead id asserts" PROPERTIES
    PASS_REGULAR_EXPRESSION "Assertion failed: alive\\(id\\)"
    FAIL_REGULAR_EXPRESSION "returned without asserting"
)

# Death test (D38): add/remove on a pool that Registry::each is iterating
# asserts through ENGINE_ASSERT_DEBUG, which compiles out under NDEBUG. Built
# and registered in Debug only, so ctest's total is engine_tests --count +
# game_tests --count + flappy_tests --count + 2 in Debug and + 1 in Release.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_executable(registry_each_guard_death_test RegistryEachGuardDeathTest.cpp)
    target_link_libraries(registry_each_guard_death_test PRIVATE engine)
    project_warnings(registry_each_guard_death_test)
    project_static_runtime(registry_each_guard_death_test)
    add_test(NAME "registry_each_guard_death_test: add inside each asserts" COMMAND registry_each_guard_death_test)
    set_tests_properties("registry_each_guard_death_test: add inside each asserts" PROPERTIES
        PASS_REGULAR_EXPRESSION "Assertion failed: iterating_ == 0"
        FAIL_REGULAR_EXPRESSION "returned without asserting"
    )
endif()

# ECS iteration benchmark (S28, D38). Not registered with ctest: run
# ecs_benchmark by hand from a Release build.
add_executable(ecs_benchmark EcsBenchmark.cpp)
target_link_libraries(ecs_benchmark PRIVATE engine)
project_warnings(ecs_benchmark)
project_static_runtime(ecs_benchmark)
