# ---------------------------------------------------------------------------
# engine — reusable 2D engine (static library).
#
# Public include roots:
#   include/               → "engine/..."
#   third_party/include/   → "external/json.hpp" (vendored nlohmann::json;
#                            engine headers expose it, so it is PUBLIC)
# Nothing else is visible, so an engine file including "game/..." fails to
# compile. tools/check_engine_boundary.cmake additionally catches relative
# includes and game names (see the root CMakeLists).
# ---------------------------------------------------------------------------
add_library(engine STATIC
    src/core/Application.cpp

    src/events/EventBus.cpp

    src/ecs/EntityFactory.cpp
    src/ecs/systems/AnimationSystem.cpp
    src/ecs/systems/CameraSystem.cpp

    src/input/InputManager.cpp

    src/render/RenderSystem.cpp
    src/render/SFMLRenderer.cpp
    src/render/atlases/Atlas.cpp
    src/render/atlases/TileAtlas.cpp

    src/resources/ResourceCache.cpp

    src/assets/AssetDatabase.cpp
    src/assets/FileSystemAssetResolver.cpp
    src/assets/metadata/AnimationAssetMetadata.cpp
    src/assets/metadata/ArchetypeDefinition.cpp
    src/assets/metadata/CollisionAssetMetadata.cpp
    src/assets/metadata/RenderAssetMetadata.cpp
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

target_compile_features(engine PUBLIC cxx_std_20)

# Logger.h tests ENGINE_DEBUG, so every consumer must see the same value.
target_compile_definitions(engine PUBLIC
    $<$<CONFIG:Debug>:ENGINE_DEBUG>
)

target_link_libraries(engine PUBLIC SFML::Graphics SFML::Window SFML::System)
