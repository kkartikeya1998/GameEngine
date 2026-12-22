# ---------------------------------------------------------------------------
# engine — reusable 2D engine (static library).
#
# Public include roots:
#   include/               → "engine/..."
#   third_party/include/   → "external/json.hpp" (vendored nlohmann::json;
#                            engine headers expose it, so it is PUBLIC)
# Nothing else is visible, so an engine file including "pokemon_rpg/..." fails to
# compile. tools/check_engine_boundary.cmake additionally catches relative
# includes and game names (see the root CMakeLists).
# ---------------------------------------------------------------------------
add_library(engine STATIC
    src/core/Application.cpp

    src/events/EventBus.cpp

    src/ecs/ComponentRegistry.cpp
    src/ecs/EngineComponents.cpp
    src/ecs/PrefabLibrary.cpp
    src/ecs/systems/AnimationSystem.cpp
    src/ecs/systems/CameraSystem.cpp

    src/input/InputManager.cpp
    src/input/SfmlInput.cpp

    src/physics/Ballistics.cpp
    src/physics/Boxes.cpp
    src/physics/Shapes.cpp
    src/physics/SpatialIndex.cpp
    src/physics/Sweep.cpp

    src/render/RenderSystem.cpp
    src/render/Culling.cpp
    src/render/SFMLRenderer.cpp

    src/resources/ResourceCache.cpp

    src/assets/AssetDatabase.cpp
    src/assets/AssetFiles.cpp
    src/assets/FileSystemAssetResolver.cpp
    src/assets/JsonReader.cpp
    src/assets/metadata/AnimationSet.cpp
    src/assets/metadata/Sheet.cpp
    src/assets/source/JsonMetadataSource.cpp
    src/utility/ExecutablePath.cpp

    src/logging/Logger.cpp
    src/logging/sinks/ConsoleSink.cpp
    src/logging/sinks/FileSink.cpp
)

target_include_directories(engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/include
)

# engine/src holds engine-private headers (the SFML backend: SFMLRenderer.h,
# resources/ResourceStorage.h), included as "render/..." / "resources/...".
# Not visible to the game or tests, so SFML stays out of the public API (D34).
target_include_directories(engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_features(engine PUBLIC cxx_std_20)

# Logger.h tests ENGINE_DEBUG, so every consumer must see the same value.
target_compile_definitions(engine PUBLIC
    $<$<CONFIG:Debug>:ENGINE_DEBUG>
)

target_link_libraries(engine PUBLIC SFML::Graphics SFML::Window SFML::System)

# The engine's tests (engine/tests/CMakeLists.txt). They need doctest and
# doctest.cmake, and the helpers of cmake/ProjectHelpers.cmake, from the
# including project.
option(ENGINE_BUILD_TESTS "Build the engine's tests and register them with CTest" ON)
if(ENGINE_BUILD_TESTS)
    add_subdirectory(tests)
endif()
