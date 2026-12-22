# ---------------------------------------------------------------------------
# check_engine_boundary.cmake — fails if engine code depends on the game.
#
#   cmake -P tools/check_engine_boundary.cmake                 (from the repo root)
#   cmake -DENGINE_DIR=<dir> -P tools/check_engine_boundary.cmake
#
# Runs on every build via the `check_engine_boundary` target (root
# CMakeLists). The compiler already rejects "pokemon_rpg/..." and "flappy/..."
# includes, because the engine's include path doesn't contain them. This also
# catches the includes themselves, and:
#   - relative includes ("../...") that could reach outside engine/
#   - game names (GameConstants, AssetPaths), even in comments
#   - SFML in the public render/ECS/asset/resource/math/input/physics
#     headers (S24, D34; input from S25, D35; physics from D234): no "sf::" and
#     no <SFML/...> include in
#     engine/include/engine/{render,ecs,assets,resources,math,input,physics}/**.
#     The SFML backend lives in engine/src.
#   - a header in engine/include or engine/src that doesn't open
#     `namespace engine`, or that has a `using namespace` (R05, D72)
# Scans engine/include, engine/src and engine/tests (from R02: the engine's
# tests must not reach the games either). third_party/ is vendored and skipped.
# Exit code: 0 = clean, non-zero (FATAL_ERROR) = violations, listed as file:line.
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED ENGINE_DIR)
    get_filename_component(ENGINE_DIR "${CMAKE_CURRENT_LIST_DIR}/../engine" ABSOLUTE)
endif()
if(NOT IS_DIRECTORY "${ENGINE_DIR}")
    message(FATAL_ERROR "check_engine_boundary: ENGINE_DIR '${ENGINE_DIR}' is not a directory")
endif()

set(forbidden "#include[ \t]*\"(game/|pokemon_rpg/|flappy/|\\.\\./)|GameConstants|AssetPaths")

file(GLOB_RECURSE sources
    "${ENGINE_DIR}/include/*.h" "${ENGINE_DIR}/include/*.hpp" "${ENGINE_DIR}/include/*.inl"
    "${ENGINE_DIR}/src/*.h" "${ENGINE_DIR}/src/*.hpp" "${ENGINE_DIR}/src/*.cpp" "${ENGINE_DIR}/src/*.inl"
    "${ENGINE_DIR}/tests/*.h" "${ENGINE_DIR}/tests/*.hpp" "${ENGINE_DIR}/tests/*.cpp")

set(violations "")
foreach(file IN LISTS sources)
    file(STRINGS "${file}" hits REGEX "${forbidden}")
    if(NOT hits)
        continue()
    endif()
    file(READ "${file}" content)
    file(RELATIVE_PATH rel "${ENGINE_DIR}/.." "${file}")
    foreach(hit IN LISTS hits)
        # Line number = newlines before the first occurrence of the line.
        string(FIND "${content}" "${hit}" pos)
        string(SUBSTRING "${content}" 0 ${pos} before)
        string(REGEX MATCHALL "\n" newlines "${before}")
        list(LENGTH newlines line)
        math(EXPR line "${line} + 1")
        string(STRIP "${hit}" hit)
        string(APPEND violations "  ${rel}:${line}: ${hit}\n")
    endforeach()
endforeach()

# SFML out of the public engine API (S24, input from S25, physics from D234).
set(sfml_forbidden "sf::|#include[ \t]*<SFML/")
set(sfml_violations "")
foreach(dir render ecs assets resources math input physics)
    file(GLOB_RECURSE public_headers "${ENGINE_DIR}/include/engine/${dir}/*.h" "${ENGINE_DIR}/include/engine/${dir}/*.hpp")
    foreach(file IN LISTS public_headers)
        file(STRINGS "${file}" hits REGEX "${sfml_forbidden}")
        file(RELATIVE_PATH rel "${ENGINE_DIR}/.." "${file}")
        foreach(hit IN LISTS hits)
            string(STRIP "${hit}" hit)
            string(APPEND sfml_violations "  ${rel}: ${hit}\n")
        endforeach()
    endforeach()
endforeach()

# Namespaces (R05, D72): every engine header declares its names in namespace
# engine, and no header pulls a namespace into the includer's scope.
file(GLOB_RECURSE engine_headers
    "${ENGINE_DIR}/include/*.h" "${ENGINE_DIR}/include/*.hpp" "${ENGINE_DIR}/include/*.inl"
    "${ENGINE_DIR}/src/*.h" "${ENGINE_DIR}/src/*.hpp" "${ENGINE_DIR}/src/*.inl")
set(namespace_violations "")
foreach(file IN LISTS engine_headers)
    file(RELATIVE_PATH rel "${ENGINE_DIR}/.." "${file}")
    file(STRINGS "${file}" opens REGEX "^namespace engine([ \t{:]|$)")
    if(NOT opens)
        string(APPEND namespace_violations "  ${rel}: no 'namespace engine'\n")
    endif()
    file(STRINGS "${file}" usings REGEX "^[ \t]*using[ \t]+namespace[ \t]")
    foreach(hit IN LISTS usings)
        string(STRIP "${hit}" hit)
        string(APPEND namespace_violations "  ${rel}: ${hit}\n")
    endforeach()
endforeach()

list(LENGTH sources count)
if(namespace_violations)
    message(FATAL_ERROR "Engine boundary violated (every engine header opens namespace engine and has no 'using namespace', D72):\n${namespace_violations}")
endif()
if(violations)
    message(FATAL_ERROR "Engine boundary violated (engine/ must not depend on the game):\n${violations}")
endif()
if(sfml_violations)
    message(FATAL_ERROR "Engine boundary violated (no SFML in public render/ecs/assets/resources/math/input/physics headers, D34/D35):\n${sfml_violations}")
endif()
message(STATUS "Engine boundary OK (${count} files scanned)")
