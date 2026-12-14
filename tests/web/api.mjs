/*
 * ======================================================================================
 *
 * ░▒▓███████▓▒░░▒▓████████▓▒░▒▓███████▓▒░       ░▒▓███████▓▒░ ░▒▓██████▓▒░▒▓████████▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓███████▓▒░░▒▓██████▓▒░ ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░      ░▒▓█▓▒░░▒▓█▓▒░▒▓█▓▒░░▒▓█▓▒░ ░▒▓█▓▒░
 * ░▒▓███████▓▒░░▒▓████████▓▒░▒▓█▓▒░░▒▓█▓▒░      ░▒▓███████▓▒░ ░▒▓██████▓▒░  ░▒▓█▓▒░
 *
 * ======================================================================================
 */

// Tests the functions that the WebAssembly build exports, as a page's Web Worker would call them.
// Usage: node api.mjs <path to benbot_web.mjs>

import assert from "node:assert/strict";
import {pathToFileURL} from "node:url";

const { default : createBenBot } = await import(pathToFileURL(process.argv[2]).href);

const bot = await createBenBot();

const newGame      = bot.cwrap("benbot_new_game", null, []);
const searchString = bot.cwrap("benbot_search", "string", [ "string", "number", "number", "number" ]);

const search = (position, { depth = 0, moveTime = 0, nodes = 0 }) => {
    const result = JSON.parse(searchString(position, depth, moveTime, nodes));
    console.log(`${position}: ${JSON.stringify(result)}`);
    return result;
};

newGame();

// each limit stops the search
{
    const result = search("startpos", { depth : 6 });
    assert.equal(result.depth, 6);
    assert.match(result.bestmove, /^[a-h][1-8][a-h][1-8][qrbn]?$/);
    assert.equal(typeof result.score.cp, "number");
    assert.ok(result.nodes > 0);
}
{
    const result = search("startpos moves e2e4 e7e5", { moveTime : 500 });
    assert.ok(result.time <= 600, `the search took ${result.time} ms`);
}
{
    // even the shortest search finds a move
    const result = search("startpos moves d2d4", { moveTime : 1 });
    assert.match(result.bestmove, /^[a-h][1-8][a-h][1-8][qrbn]?$/);
}
{
    // the search checks the node limit now & then, so it can go a little past it
    const result = search("startpos moves e2e4", { nodes : 10000 });
    assert.ok(result.nodes < 20000, `the search took ${result.nodes} nodes`);
}

// mate scores are in plies, & negative for the side getting mated
assert.deepEqual(search("fen 6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", { depth : 6 }).score, { mate : 1 });
assert.equal(search("fen 6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1", { depth : 6 }).bestmove, "d1d8");
assert.deepEqual(search("fen k7/8/1K6/8/8/8/8/7R b - - 0 1", { depth : 6 }).score, { mate : -2 });

// with no legal moves there's no best move, & the score says whether it's checkmate or stalemate
{
    const result = search("fen 3R2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 1 1", { depth : 4 });
    assert.equal(result.bestmove, null);
    assert.deepEqual(result.score, { mate : 0 });
}
{
    const result = search("fen 7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", { depth : 4 });
    assert.equal(result.bestmove, null);
    assert.deepEqual(result.score, { cp : 0 });
}

// a position that can't be parsed is an error, not a crash
assert.equal(typeof search("fen not a position", { depth : 4 }).error, "string");

console.log("All tests passed");
