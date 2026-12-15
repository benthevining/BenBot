# BenBot

A UCI chess engine.

This is a command-line chess playing program, designed to be used with a chess GUI.

## Strength

We are currently using a handcrafted evaluation. The engine's Elo is estimated at 2800 ± 24 (v1.8.0), from a gauntlet against Stockfish's `UCI_Elo` levels (see `tests/fastchess/README.md`).

## Repository layout

* `libutil/` has general utilities that aren't specific to chess
* Board representation and move generation is in `libchess/`
* Evaluation and search is in `libbenbot/`
* `ben-bot/` is the actual engine executable
* `gui/` contains the implementation of the ImGUI app
* `tools/tuner/` is the eval tuner

See each subdirectory's readme for details.

### Dependency graph

```mermaid
graph BT
    libutil
    libchess --> libutil
    resources["resources (embedded data)"]
    libbenbot --> libchess
    libbenbot --> resources

    ben_bot(["ben_bot (engine)"]) --> libbenbot
    benbot_web(["benbot_web (WebAssembly)"]) --> libbenbot

    tuner_lib --> libbenbot
    benbot_tuner(["benbot_tuner"]) --> tuner_lib

    gui_resources --> libchess
    libgui --> libbenbot
    libgui --> resources
    libgui --> gui_resources
    glfw_wrapper --> libgui
    glfw_wrapper --> gui_resources
    benbot_gui(["benbot_gui"]) --> libgui
    benbot_gui --> glfw_wrapper
```

Rounded boxes are executables & the rest are static libraries. The GUI targets are only built with `BENBOT_GUI` & the tuner targets with `BENBOT_TUNER`. A build with Emscripten makes `benbot_web` in place of `ben_bot`; see [web/README.md](web/README.md).

## Links

* [Lichess profile](https://lichess.org/@/ben-bot)
* [Documentation](http://benthevining.github.io/BenBot/)
* [CDash dashboard](https://my.cdash.org/index.php?project=ben-bot)
* [Latest release](https://github.com/benthevining/BenBot/releases/latest)

## Building

Building requires CMake and C++23.

All dependencies are fetched via `FetchContent`, so everything should "just work" out of the box.

CMake presets are provided for IDE integration, but are not mandatory.

Notes on building:
* If using `gcc`, at least version 14 is required
* Clang on Linux may need the `-stdlib=libc++` flag in order to find `std::expected`. This flag is added by the `clang` configure preset.

Our automated CI & releases include the following builds:

|    OS    | Compiler |
|:--------:|:--------:|
|  Ubuntu  |  Clang   |
|  Ubuntu  |   GCC    |
| Windows  |  Clang   |
| Windows  |   MSVC   |
|  MacOS   |  Clang   |

### CMake options

* `BENBOT_GUI`: if on, builds the ImGUI app (defaults to off unless this is the top-level project)

> [!NOTE]
> The GUI application has additional dependencies & requirements, which may vary by target platform. See `gui/README.md` for details.

## Thanks

Special thanks to the following open source chess projects, which have provided guidance and inspiration (in no particular order):
* [Stockfish](https://github.com/official-stockfish/Stockfish)
* [Ethereal](https://github.com/AndyGrant/Ethereal)
* [Stormphrax](https://github.com/Ciekce/Stormphrax)
* [Coding Adventure Chess Bot](https://github.com/SebLague/Chess-Coding-Adventure)
