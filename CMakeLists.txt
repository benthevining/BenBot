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
    VERSION 1.7.7
    LANGUAGES CXX C
    DESCRIPTION "A chess engine"
    HOMEPAGE_URL "https://github.com/benthevining/BenBot"
)

option (BENBOT_GUI "Build the imgui app" "${PROJECT_IS_TOP_LEVEL}")
option (BENBOT_TUNER "Build the eval tuner" OFF)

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
add_subdirectory (ben-bot)

if (BENBOT_GUI)
    # Visual Studio solutions don't contain targets from EXCLUDE_FROM_ALL subdirectories, so cmake
    # --build --target benbot_gui couldn't find the GUI project
    if (CMAKE_GENERATOR MATCHES "^Visual Studio")
        add_subdirectory (gui)
    else ()
        add_subdirectory (gui EXCLUDE_FROM_ALL)
    endif ()
endif ()

if (BENBOT_TUNER)
    add_subdirectory (tools/tuner)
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
