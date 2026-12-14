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

#[[
This module creates a Fathom::fathom static library, for probing Syzygy endgame tablebases.
Fathom is MIT licensed; see its LICENSE file, which is installed alongside BenBot.
]]

set_package_properties (
    Fathom PROPERTIES URL "https://github.com/jdart1/Fathom"
    DESCRIPTION "Syzygy tablebase probing library"
)

set (Fathom_FOUND TRUE)

if (TARGET Fathom::fathom)
    return ()
endif ()

# Fathom has no recent tags, so this is pinned to a commit
FetchContent_Declare (
    Fathom
    SYSTEM
    GIT_REPOSITORY "https://github.com/jdart1/Fathom.git"
    GIT_TAG c9c6fef0dddc05d2e242c183acf5833149ab676d
    SOURCE_SUBDIR foo # Fathom has no CMakeLists.txt
    OVERRIDE_FIND_PACKAGE
)

FetchContent_MakeAvailable (Fathom)

find_package (Threads REQUIRED)

# tbprobe.c #includes tbchess.c, so it's the only source file to compile
add_library (fathom STATIC "${fathom_SOURCE_DIR}/src/tbprobe.c")

target_include_directories (fathom SYSTEM PUBLIC "${fathom_SOURCE_DIR}/src")

target_link_libraries (fathom PRIVATE Threads::Threads)

set_target_properties (fathom PROPERTIES C_STANDARD 11 C_CLANG_TIDY "" C_INCLUDE_WHAT_YOU_USE "")

# Fathom isn't written to BenBot's warning flags, so turn warnings off for it. MSVC also needs C11
# atomics turned on explicitly for <stdatomic.h>, & its warnings about strcpy() & strcat() are
# errors even with /W0 unless they're turned off with _CRT_SECURE_NO_WARNINGS
if (MSVC)
    target_compile_options (fathom PRIVATE /W0 /experimental:c11atomics)
    target_compile_definitions (fathom PRIVATE _CRT_SECURE_NO_WARNINGS)
else ()
    target_compile_options (fathom PRIVATE -w -Wno-pedantic-errors)
endif ()

# Fathom uses the _mm_popcnt_u64() intrinsic whenever _MSC_VER is defined, which Clang on Windows
# can't compile without -mpopcnt, so GCC & Clang use the builtin, which picks the instruction if the
# target has it
if (CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_definitions (fathom PRIVATE "TB_CUSTOM_POP_COUNT=__builtin_popcountll")
endif ()

install (FILES "${fathom_SOURCE_DIR}/LICENSE" TYPE DOC RENAME Fathom-LICENSE COMPONENT ben_bot)
install (FILES "${fathom_SOURCE_DIR}/LICENSE" TYPE DOC RENAME Fathom-LICENSE COMPONENT benbot_web)

add_library (Fathom::fathom ALIAS fathom)
