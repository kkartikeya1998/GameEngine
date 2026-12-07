# ---------------------------------------------------------------------------
# check_engine_boundary.cmake — fails if engine code depends on the game.
#
#   cmake -P tools/check_engine_boundary.cmake                 (from the repo root)
#   cmake -DENGINE_DIR=<dir> -P tools/check_engine_boundary.cmake
#
# Runs on every build via the `check_engine_boundary` target (root
# CMakeLists). The compiler already rejects "game/..." includes, because the
# engine's include path doesn't contain them. This also catches:
#   - relative includes ("../...") that could reach outside engine/
#   - game names (GameConstants, AssetPaths), even in comments
# Scans engine/include and engine/src. third_party/ is vendored and skipped.
# Exit code: 0 = clean, non-zero (FATAL_ERROR) = violations, listed as file:line.
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED ENGINE_DIR)
    get_filename_component(ENGINE_DIR "${CMAKE_CURRENT_LIST_DIR}/../engine" ABSOLUTE)
endif()
if(NOT IS_DIRECTORY "${ENGINE_DIR}")
    message(FATAL_ERROR "check_engine_boundary: ENGINE_DIR '${ENGINE_DIR}' is not a directory")
endif()

set(forbidden "#include[ \t]*\"(game/|\\.\\./)|GameConstants|AssetPaths")

file(GLOB_RECURSE sources
    "${ENGINE_DIR}/include/*.h" "${ENGINE_DIR}/include/*.hpp" "${ENGINE_DIR}/include/*.inl"
    "${ENGINE_DIR}/src/*.h" "${ENGINE_DIR}/src/*.hpp" "${ENGINE_DIR}/src/*.cpp" "${ENGINE_DIR}/src/*.inl")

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

list(LENGTH sources count)
if(violations)
    message(FATAL_ERROR "Engine boundary violated (engine/ must not depend on the game):\n${violations}")
endif()
message(STATUS "Engine boundary OK (${count} files scanned)")
