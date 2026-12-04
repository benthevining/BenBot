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

FetchContent_Declare (
    magic_enum
    SYSTEM
    GIT_REPOSITORY "https://github.com/Neargye/magic_enum.git"
    GIT_TAG v0.9.7
    GIT_SHALLOW ON
    FIND_PACKAGE_ARGS 0.9.7
)

FetchContent_Declare (
    inplace_vector
    SYSTEM
    GIT_REPOSITORY "https://github.com/bemanproject/inplace_vector.git"
    GIT_TAG origin/main
    FIND_PACKAGE_ARGS 1.0.0
)

FetchContent_MakeAvailable (magic_enum inplace_vector)

add_library (libchess STATIC)

target_compile_features (libchess PUBLIC cxx_std_23)

target_link_libraries (
    libchess PUBLIC magic_enum::magic_enum beman::inplace_vector ben_bot::libutil
)

set_target_properties (
    libchess PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
                        VERIFY_INTERFACE_HEADER_SETS ON
)

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # needed for declaring large array of Zobrist keys
    set_property (SOURCE src/game/Zobrist.cpp APPEND PROPERTY COMPILE_OPTIONS -fbracket-depth=767)
endif ()

file (GLOB_RECURSE libchess_headers LIST_DIRECTORIES false
      CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/include/libchess/*.hpp"
)

file (GLOB_RECURSE libchess_sources LIST_DIRECTORIES false
      CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/*.[c,h]pp" # include private headers too
)

target_sources (
    libchess PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${libchess_headers}
    PRIVATE ${libchess_sources}
)

target_include_directories (libchess PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src/")

source_group (TREE "${CMAKE_CURRENT_LIST_DIR}" FILES ${libchess_headers} ${libchess_sources})

# embed the openings data (used by the ECO classifier) into a generated source file

set (openings_data_dir "${CMAKE_CURRENT_LIST_DIR}/data/openings")
set (openings_embed_script "${CMAKE_CURRENT_LIST_DIR}/cmake/EmbedOpenings.cmake")
set (openings_source "${CMAKE_CURRENT_BINARY_DIR}/generated/OpeningsData.cpp")

file (GLOB openings_data_files LIST_DIRECTORIES false CONFIGURE_DEPENDS
                                                      "${openings_data_dir}/*.tsv"
)

add_custom_command (
    OUTPUT "${openings_source}"
    COMMAND "${CMAKE_COMMAND}" -D "INPUT_DIR=${openings_data_dir}" -D
            "OUTPUT_FILE=${openings_source}" -P "${openings_embed_script}"
    DEPENDS ${openings_data_files} "${openings_embed_script}"
    COMMENT "Embedding openings data for libchess"
    VERBATIM
)

target_sources (libchess PRIVATE "${openings_source}")

source_group (generated FILES "${openings_source}")

add_library (ben_bot::libchess ALIAS libchess)
