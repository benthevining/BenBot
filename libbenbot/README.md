# libbenbot

This library defines BenBot's evaluation and search logic. This is implemented as a library to make it easy to embed the engine into other applications.

Include style is:
```cpp
#include <libbenbot/search/Search.hpp>
```

## Design

This library avoids global state and encapsulates the resources needed to perform a search into a context object. Its interface aims to support both sequential playing of entire games, or one-off searches from a set position.

The core search logic does not depend on the UCI protocol; the `engine/` directory contains code that adapts this library's search logic into the UCI wrapper.

Search results are reported through a set of callbacks (`search::Callbacks`). The `ben_bot` executable runs a `CLIEngine`, which prints them in UCI format (or pretty-printed). Other consumers collect them instead of printing them: `ResultCollectorEngine` is a UCI engine that does this (used by the GUI), & `search::ResultCollector` does it for a single search context (used by the bench & the unit tests).

## CMake

### Targets

* `ben_bot::libbenbot`: library target

## Dependencies

* [termcolor](https://github.com/ikalnytskyi/termcolor), for printing colored terminal output
* [nlohmann_json](https://json.nlohmann.me/), for JSON serialization of configuration file
