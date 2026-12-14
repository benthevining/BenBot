# BenBot for the web

This directory contains the `benbot_web` target, BenBot compiled to WebAssembly with [Emscripten](https://emscripten.org/) so that it can play in a web browser. A build with Emscripten makes this target in place of `ben_bot`.

It isn't a UCI engine. The UCI engine reads commands on one thread & searches on another, & a browser only lets a page share memory between threads if the page is cross-origin isolated. So this build searches on whichever thread calls it, which should be a Web Worker: a search blocks the worker until it's done, & can't be stopped part of the way through, so every search needs a depth, time or node limit. Terminating the worker is the only way to stop one early.

## Building

Activate the [emsdk](https://emscripten.org/docs/getting_started/downloads.html), so that the `EMSDK` environment variable is set, & then:

```sh
cmake --preset web
cmake --build --preset web-release
```

This writes `benbot_web.mjs` & `benbot_web.wasm` to `Builds/web/web/Release/`. Serve both from the same directory. Each release has them too, in `BenBot-web.zip`.

## Using it

`benbot_web.mjs` is an ES module whose default export, `createBenBot()`, loads the engine. It exports three functions:

* `benbot_new_game()` clears the transposition table & history, like UCI's `ucinewgame`.
* `benbot_search(position, depth, moveTimeMs, maxNodes)` searches & returns a JSON string. `position` is the arguments of a UCI `position` command, with the game's moves so that the search sees repetitions, & each limit is 0 for none. `WebEngine.cpp` documents the result.
* `benbot_bench()` runs the UCI engine's `bench` searches, one at a time, & returns `{"nodes": ..., "time": ...}`. The node count should match the native bench.

In a module worker:

```js
import createBenBot from "./benbot_web.mjs";

const bot = await createBenBot();
const newGame = bot.cwrap("benbot_new_game", null, []);
const search = bot.cwrap("benbot_search", "string", ["string", "number", "number", "number"]);

newGame();

// {"bestmove":"g1f3","depth":13,"nodes":473613,"score":{"cp":60},"time":2000}
const result = JSON.parse(search("startpos moves e2e4 e7e5", 0, 2000, 0));
```

The engine doesn't check that the moves are legal, so check them before sending them.

A page with a Content-Security-Policy needs `'wasm-unsafe-eval'` in its `script-src` to compile the engine.

## Tests

In a build with Emscripten, `tests/web/` takes the place of the other tests, which need `ben_bot`. Its tests run under Node: `api.mjs` tests the exported functions, & `bench.mjs` prints the bench the way `ben_bot bench` does, so CI checks that it matches the native builds'.

## CMake

### Targets

* `ben_bot::web`: executable target (an ES module & its `.wasm`)

### Install components

* `benbot_web`: `benbot_web.mjs` & `benbot_web.wasm` (in `bin/`) & Fathom's license
