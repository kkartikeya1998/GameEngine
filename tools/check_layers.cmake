# ---------------------------------------------------------------------------
# check_layers.cmake — fails if a game layer includes a layer it may not.
#
#   cmake -P tools/check_layers.cmake                 (the RPG, from the repo root)
#   cmake -DGAME=flappy -P tools/check_layers.cmake   (Flappy)
#   cmake -DGAME=<name> [-DGAME_DIR=<dir>] [-DINCLUDE_DIR=<dir>] [-DSRC_DIR=<dir>]
#         [-DLAYERS=<file>] -P tools/check_layers.cmake
#
# Runs on every build via the `check_layers` (the RPG) and
# `check_flappy_layers` targets (root CMakeLists). GAME is the game's include
# prefix: "pokemon_rpg" (the default) or "flappy". Every game has the same
# shape (D71), so the rest defaults from GAME_DIR (games/<GAME>): its headers
# INCLUDE_DIR = <GAME_DIR>/include/<GAME>, its sources SRC_DIR = <GAME_DIR>/src,
# its layer table LAYERS = <GAME_DIR>/layers.cmake (`layers`,
# `allowed_<layer>`, `table_doc`). The layer of a file is its first directory
# under INCLUDE_DIR or SRC_DIR; the layer of an include is the <dir> in
# #include "<GAME>/<dir>/...". A layer may include itself and the layers
# listed for it. Also reported:
#   - a file whose directory is not a known layer (add it to the table first)
#   - an include of another game's folder (the games share only the engine)
#   - relative includes ("../...") that could hide a dependency
#   - a header that doesn't open `namespace <GAME>`, or has a `using namespace`
#     (R05, D72)
# Engine, SFML, external and standard headers are not checked here.
# Exit code: 0 = clean, non-zero (FATAL_ERROR) = violations, listed as file:line.
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)

get_filename_component(repo_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(games pokemon_rpg flappy)
if(NOT DEFINED GAME)
    set(GAME pokemon_rpg)
endif()
if(NOT GAME IN_LIST games)
    message(FATAL_ERROR "check_layers: unknown GAME '${GAME}' (one of: ${games})")
endif()
if(NOT DEFINED GAME_DIR)
    set(GAME_DIR "${repo_root}/games/${GAME}")
endif()
if(NOT DEFINED INCLUDE_DIR)
    set(INCLUDE_DIR "${GAME_DIR}/include/${GAME}")
endif()
if(NOT DEFINED SRC_DIR)
    set(SRC_DIR "${GAME_DIR}/src")
endif()
if(NOT DEFINED LAYERS)
    set(LAYERS "${GAME_DIR}/layers.cmake")
endif()
# Absolute, "/"-separated and without a trailing slash, like the globbed files.
foreach(var INCLUDE_DIR SRC_DIR LAYERS)
    file(TO_CMAKE_PATH "${${var}}" ${var})
    get_filename_component(${var} "${${var}}" ABSOLUTE)
endforeach()
if(NOT IS_DIRECTORY "${INCLUDE_DIR}" OR NOT IS_DIRECTORY "${SRC_DIR}")
    message(FATAL_ERROR "check_layers: '${INCLUDE_DIR}' or '${SRC_DIR}' is not a directory")
endif()
if(NOT EXISTS "${LAYERS}")
    message(FATAL_ERROR "check_layers: no layer table '${LAYERS}'")
endif()

include("${LAYERS}")

set(include_regex "#include[ \t]*\"(pokemon_rpg/|flappy/|\.\./)")

set(sources "")
foreach(root IN ITEMS "${INCLUDE_DIR}" "${SRC_DIR}")
    file(GLOB_RECURSE found
        "${root}/*.h" "${root}/*.hpp" "${root}/*.inl" "${root}/*.cpp")
    list(APPEND sources ${found})
endforeach()

set(violations "")
foreach(file IN LISTS sources)
    file(RELATIVE_PATH rel "${repo_root}" "${file}")
    # <INCLUDE_DIR>/<layer>/... or <SRC_DIR>/<layer>/...
    string(FIND "${file}" "${INCLUDE_DIR}/" in_include)
    if(in_include EQUAL 0)
        file(RELATIVE_PATH in_game "${INCLUDE_DIR}" "${file}")
    else()
        file(RELATIVE_PATH in_game "${SRC_DIR}" "${file}")
    endif()
    string(FIND "${in_game}" "/" slash)
    if(slash EQUAL -1)
        string(APPEND violations "  ${rel}: not inside a layer directory\n")
        continue()
    endif()
    string(SUBSTRING "${in_game}" 0 ${slash} layer)
    if(NOT layer IN_LIST layers)
        string(APPEND violations "  ${rel}: '${layer}' is not a layer of ${table_doc}\n")
        continue()
    endif()

    file(STRINGS "${file}" hits REGEX "${include_regex}")
    if(NOT hits)
        continue()
    endif()
    file(READ "${file}" content)
    foreach(hit IN LISTS hits)
        set(reason "")
        if(hit MATCHES "#include[ \t]*\"\.\./")
            set(reason "relative include")
        elseif(hit MATCHES "#include[ \t]*\"(pokemon_rpg|flappy)/" AND NOT CMAKE_MATCH_1 STREQUAL GAME)
            set(reason "${GAME} may not include another game (${CMAKE_MATCH_1}/)")
        elseif(hit MATCHES "#include[ \t]*\"${GAME}/([^/\"]+)/")
            set(target "${CMAKE_MATCH_1}")
            if(NOT target STREQUAL layer AND NOT target IN_LIST allowed_${layer})
                set(reason "${layer} may not include ${target}")
            endif()
        else()
            set(reason "${GAME} include outside a layer directory")
        endif()
        if(NOT reason)
            continue()
        endif()
        # Line number = newlines before the first occurrence of the line.
        string(FIND "${content}" "${hit}" pos)
        string(SUBSTRING "${content}" 0 ${pos} before)
        string(REGEX MATCHALL "\n" newlines "${before}")
        list(LENGTH newlines line)
        math(EXPR line "${line} + 1")
        string(STRIP "${hit}" hit)
        string(APPEND violations "  ${rel}:${line}: ${hit}  (${reason})\n")
    endforeach()
endforeach()

# Namespaces (R05, D72): every header declares its names in namespace <GAME>,
# and no header pulls a namespace into the includer's scope.
foreach(file IN LISTS sources)
    if(NOT file MATCHES "\\.(h|hpp|inl)$")
        continue()
    endif()
    file(RELATIVE_PATH rel "${repo_root}" "${file}")
    file(STRINGS "${file}" opens REGEX "^namespace ${GAME}([ \t{:]|$)")
    if(NOT opens)
        string(APPEND violations "  ${rel}: no 'namespace ${GAME}'\n")
    endif()
    file(STRINGS "${file}" usings REGEX "^[ \t]*using[ \t]+namespace[ \t]")
    foreach(hit IN LISTS usings)
        string(STRIP "${hit}" hit)
        string(APPEND violations "  ${rel}: ${hit}  (no 'using namespace' in a header)\n")
    endforeach()
endforeach()

list(LENGTH sources count)
if(violations)
    message(FATAL_ERROR "${GAME} layers violated (see ${table_doc}):\n${violations}")
endif()
message(STATUS "${GAME} layers OK (${count} files scanned)")
