# ---------------------------------------------------------------------------
# check_layers.cmake — fails if a game layer includes a layer it may not.
#
#   cmake -P tools/check_layers.cmake                 (the RPG, from the repo root)
#   cmake -DGAME=flappy -P tools/check_layers.cmake   (Flappy)
#   cmake -DGAME_ROOT=<repo root> [-DGAME=<name>] -P tools/check_layers.cmake
#
# Runs on every build via the `check_layers` and `check_flappy_layers` targets
# (root CMakeLists). GAME is the game's folder name: "game" (the RPG,
# ARCHITECTURE.md §3.2, the default) or "flappy" (docs/flappy/PLAN.md). The
# layer of a file is its first directory under include/<GAME> or src/<GAME>;
# the layer of an include is the <dir> in #include "<GAME>/<dir>/...". A layer
# may include itself and the layers listed for it below. Also reported:
#   - a file whose directory is not a known layer (add it to the table first)
#   - an include of another game's folder (the games share only the engine)
#   - relative includes ("../...") that could hide a dependency
# Engine, SFML, external and standard headers are not checked here.
# Exit code: 0 = clean, non-zero (FATAL_ERROR) = violations, listed as file:line.
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED GAME_ROOT)
    get_filename_component(GAME_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()
if(NOT DEFINED GAME)
    set(GAME game)
endif()
set(games game flappy)
if(NOT GAME IN_LIST games)
    message(FATAL_ERROR "check_layers: unknown GAME '${GAME}' (one of: ${games})")
endif()
if(NOT IS_DIRECTORY "${GAME_ROOT}/include/${GAME}" OR NOT IS_DIRECTORY "${GAME_ROOT}/src/${GAME}")
    message(FATAL_ERROR "check_layers: '${GAME_ROOT}' has no include/${GAME} and src/${GAME}")
endif()

if(GAME STREQUAL "game")
    # ARCHITECTURE.md §3.2: layer -> the other layers it may include.
    set(allowed_core    "")
    set(allowed_events  "core")
    set(allowed_content "core")
    set(allowed_world   "core;content")
    set(allowed_ecs     "core;content;world;events")
    set(allowed_domain  "core;content;world;ecs;events")
    set(allowed_session "core;content;world;ecs;events;domain")
    set(allowed_state   "core;content;world;ecs;events;domain;session;ui")
    set(allowed_ui      "core;content;world;ecs;events;domain;session;state")
    set(allowed_app     "core;content;world;ecs;events;domain;session;state;ui")
    set(layers core events content world ecs domain session state ui app)
    set(table_doc "ARCHITECTURE.md §3.2")
else()
    # docs/flappy/PLAN.md: core <- events <- content <- ecs <- domain <- session <- state <- app.
    set(allowed_core    "")
    set(allowed_events  "core")
    set(allowed_content "core")
    set(allowed_ecs     "core;content;events")
    set(allowed_domain  "core;content;ecs;events")
    set(allowed_session "core;content;ecs;events;domain")
    set(allowed_state   "core;content;ecs;events;domain;session")
    set(allowed_app     "core;content;ecs;events;domain;session;state")
    set(layers core events content ecs domain session state app)
    set(table_doc "docs/flappy/PLAN.md")
endif()

set(include_regex "#include[ \t]*\"(game/|flappy/|\.\./)")

set(sources "")
foreach(root IN ITEMS include/${GAME} src/${GAME})
    file(GLOB_RECURSE found
        "${GAME_ROOT}/${root}/*.h" "${GAME_ROOT}/${root}/*.hpp" "${GAME_ROOT}/${root}/*.inl"
        "${GAME_ROOT}/${root}/*.cpp")
    list(APPEND sources ${found})
endforeach()

set(violations "")
foreach(file IN LISTS sources)
    file(RELATIVE_PATH rel "${GAME_ROOT}" "${file}")
    # include/<GAME>/<layer>/... or src/<GAME>/<layer>/...
    string(REGEX REPLACE "^(include|src)/${GAME}/" "" in_game "${rel}")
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
        elseif(hit MATCHES "#include[ \t]*\"(game|flappy)/" AND NOT CMAKE_MATCH_1 STREQUAL GAME)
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

list(LENGTH sources count)
if(violations)
    message(FATAL_ERROR "${GAME} layers violated (see ${table_doc}):\n${violations}")
endif()
message(STATUS "${GAME} layers OK (${count} files scanned)")
