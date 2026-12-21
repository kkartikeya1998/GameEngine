# ---------------------------------------------------------------------------
# Helpers shared by the engine, the games and their tests (restructure R01).
# Included once by the root CMakeLists.txt, so every subdirectory can call them.
#
#   project_warnings(<target>)
#       -Wall -Wextra on GNU and Clang. Today only the test, death-test and
#       benchmark executables use it; the libraries build without it.
#
#   project_static_runtime(<target>)
#       MinGW: link the C++ runtime statically (D11). The build runs test
#       executables (doctest_discover_tests), and a shell whose PATH finds
#       another toolchain's libstdc++-6.dll first (e.g. Git for Windows'
#       mingw64) fails them with 0xc0000139.
#
#   add_project_tests(<target> SOURCES <files...> [LIBS <libs...>])
#       A doctest executable: the sources plus the shared entry point
#       (cmake/doctest_main.cpp), doctest::doctest and LIBS linked, the two
#       helpers above, and every TEST_CASE registered with CTest under
#       "<target>: <case>". Needs doctest.cmake included first. A case with a
#       ";" in its name fails the build: CTest would never run it
#       (tools/check_test_names.cmake).
#
#   copy_assets_next_to(<exe> <source dir> TARGET <name> [DEST <folder>]
#                       [CLEAN] [EXTRA_FILES <files...> EXTRA_DEST <subfolder>])
#       A custom target <name>, built every time and before <exe>, that copies
#       <source dir> to <exe dir>/<folder> (default: the source folder's name).
#       CLEAN removes the old copy first, for content found by folder (D42),
#       where a file deleted from the source would otherwise still load.
#       EXTRA_FILES are copied into <exe dir>/<folder>/<subfolder>.
# ---------------------------------------------------------------------------
include_guard(GLOBAL)

# Read by add_project_tests, which runs in other directories.
set(PROJECT_HELPERS_DIR ${CMAKE_CURRENT_LIST_DIR})

function(project_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

function(project_static_runtime target)
    if(MINGW)
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++ -static)
    endif()
endfunction()

function(add_project_tests target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "SOURCES;LIBS")
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "add_project_tests(${target}): SOURCES is empty")
    endif()
    add_executable(${target} ${PROJECT_HELPERS_DIR}/doctest_main.cpp ${ARG_SOURCES})
    target_link_libraries(${target} PRIVATE ${ARG_LIBS} doctest::doctest)
    project_warnings(${target})
    project_static_runtime(${target})
    # Before the discovery, which is a command after the link too.
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} "-DTEST_EXECUTABLE=$<TARGET_FILE:${target}>"
                -P ${PROJECT_HELPERS_DIR}/../tools/check_test_names.cmake
        VERBATIM
    )
    doctest_discover_tests(${target} TEST_PREFIX "${target}: ")
endfunction()

function(copy_assets_next_to exe source_dir)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "CLEAN" "TARGET;DEST;EXTRA_DEST" "EXTRA_FILES")
    if(NOT ARG_TARGET)
        message(FATAL_ERROR "copy_assets_next_to(${exe}): TARGET is required")
    endif()
    if(NOT ARG_DEST)
        get_filename_component(ARG_DEST "${source_dir}" NAME)
    endif()
    set(dest "$<TARGET_FILE_DIR:${exe}>/${ARG_DEST}")

    set(commands "")
    if(ARG_CLEAN)
        list(APPEND commands COMMAND ${CMAKE_COMMAND} -E rm -rf ${dest})
    endif()
    # Plain copy_directory: copy_directory_if_different needs CMake 3.26.
    list(APPEND commands COMMAND ${CMAKE_COMMAND} -E copy_directory ${source_dir} ${dest})
    if(ARG_EXTRA_FILES)
        list(APPEND commands
            COMMAND ${CMAKE_COMMAND} -E make_directory ${dest}/${ARG_EXTRA_DEST}
            COMMAND ${CMAKE_COMMAND} -E copy ${ARG_EXTRA_FILES} ${dest}/${ARG_EXTRA_DEST})
    endif()

    add_custom_target(${ARG_TARGET} ALL
        ${commands}
        COMMENT "Copying ${ARG_DEST} next to ${exe}"
        VERBATIM
    )
    add_dependencies(${exe} ${ARG_TARGET})
endfunction()
