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

# BenBot's WebAssembly build, for running the engine in a web browser. This directory replaces
# ben-bot/ when building with Emscripten; see this directory's README.

if (NOT EMSCRIPTEN)
    message (FATAL_ERROR "The web directory can only be built with Emscripten")
endif ()

add_executable (benbot_web WebEngine.cpp)

target_compile_features (benbot_web PRIVATE cxx_std_23)

# an ES module, which loads benbot_web.wasm from the same directory
set_target_properties (benbot_web PROPERTIES SUFFIX ".mjs")

target_link_libraries (
    benbot_web PRIVATE ben_bot::libbenbot ben_bot::resources nlohmann_json::nlohmann_json
)

# cmake-format: off
target_link_options (
    benbot_web PRIVATE
    # an ES module exporting a function, createBenBot(), that loads the engine
    -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createBenBot
    # node is only for running it from the command line, such as in a test
    -sENVIRONMENT=worker,node
    -sEXPORTED_FUNCTIONS=_benbot_search,_benbot_new_game,_benbot_bench
    -sEXPORTED_RUNTIME_METHODS=ccall,cwrap
    # the transposition table alone is 16 MB, more than the default heap
    -sALLOW_MEMORY_GROWTH=1
    # the search recurses once per ply. A native search thread reserves 64 MB of stack
    # (search::THREAD_STACK_SIZE), but here the stack is allocated up front. 8 MB leaves plenty
    # of room: 8-second searches of deep endgames (to depth 29) fit in 1 MB
    -sSTACK_SIZE=8MB
)
# cmake-format: on

add_executable (ben_bot::web ALIAS benbot_web)

# the .mjs & the .wasm it loads go in the same directory
install (TARGETS benbot_web RUNTIME COMPONENT benbot_web)
install (FILES "$<TARGET_FILE_DIR:benbot_web>/benbot_web.wasm" TYPE BIN COMPONENT benbot_web)

cpack_add_component (
    benbot_web DISPLAY_NAME "BenBot (WebAssembly)" DESCRIPTION "BenBot for web browsers"
    GROUP ben_bot_all
)
