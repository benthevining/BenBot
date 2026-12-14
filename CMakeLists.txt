# ======================================================================================
#
# ░▒▓███████▓▒░░▒▓████████▓▒░▒▓███████▓▒░       ░▒▓███████▓▒░ ░▒▓██████▓▒░▒▓████████▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓███████▓▒░░▒▓██████▓▒░ ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
# ░▒▓███████▓▒░░▒▓████████▓▒░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░ ░▒▓██████▓▒░  ░▒▓█▓▒░
#
# ======================================================================================

cmake_minimum_required (VERSION 4.0.0 FATAL_ERROR)

project (
    BenBot
    VERSION 1.8.0
    LANGUAGES CXX C
    DESCRIPTION "A chess engine"
    HOMEPAGE_URL "https://github.com/benthevining/BenBot"
)

option (BENBOT_GUI "Build the imgui app" "${PROJECT_IS_TOP_LEVEL}")

# includes used throughout the various directories
include (CPackComponent)
include (FeatureSummary)
include (FetchContent)

cpack_add_component_group (
    ben_bot_all DISPLAY_NAME "BenBot" DESCRIPTION "All components of BenBot" EXPANDED BOLD_TITLE
)

add_subdirectory (libutil)
add_subdirectory (libchess)
add_subdirectory (libbenbot)

if (EMSCRIPTEN)
    # the UCI engine needs a thread of its own to search on, which a browser doesn't give it, so the
    # WebAssembly build has its own interface instead (see web/README.md)
    add_subdirectory (web)
else ()
    add_subdirectory (ben-bot)
endif ()

if (BENBOT_GUI)
    # Visual Studio solutions don't contain targets from EXCLUDE_FROM_ALL subdirectories, so cmake
    # --build --target benbot_gui couldn't find the GUI project
    if (CMAKE_GENERATOR MATCHES "^Visual Studio")
        add_subdirectory (gui)
    else ()
        add_subdirectory (gui EXCLUDE_FROM_ALL)
    endif ()
endif ()

# the eval tuner isn't built by default; build the benbot_tuner target to get it
if (CMAKE_GENERATOR MATCHES "^Visual Studio")
    # see the GUI's comment above
    add_subdirectory (tools/tuner)
else ()
    add_subdirectory (tools/tuner EXCLUDE_FROM_ALL)
endif ()

if (PROJECT_IS_TOP_LEVEL)
    include (CTest)
endif ()

if (BUILD_TESTING)
    enable_testing ()

    add_subdirectory (tests)
endif ()

add_subdirectory (docs)

if (PROJECT_IS_TOP_LEVEL)
    include (CPack)
    feature_summary (WHAT ALL DEFAULT_DESCRIPTION)
endif ()
