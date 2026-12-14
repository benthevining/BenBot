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

/** @file
    The functions that BenBot's WebAssembly build exports to JavaScript. The browser has no
    threads to spare without cross-origin isolation, so instead of running the UCI loop, this
    build searches on whichever thread calls ``benbot_search()``, which should be a Web Worker:
    a search blocks its thread until it's done, & can't be stopped part of the way through.
 */

#include <chrono>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <emscripten/emscripten.h>
#include <expected>
#include <functional>
#include <libbenbot/Resources.hpp>
#include <libbenbot/search/Context.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/EPD.hpp>
#include <libchess/notation/UCI.hpp>
#include <libchess/uci/CommandParsing.hpp>
#include <libutil/Strings.hpp>
#include <memory>
#include <nlohmann/json.hpp>
#include <numeric>
#include <string>
#include <vector>

namespace {

using ben_bot::search::Context;
using chess::game::Position;
using nlohmann::json;

struct [[nodiscard]] State final {
    // one context is kept for the whole game, so its transposition table & history carry over
    // from one move to the next, as they do in the UCI engine
    Context context;

    // the string that benbot_search() returns a pointer to; it must outlive the call
    std::string lastResult;
};

[[nodiscard]] auto get_state() -> State&
{
    // on the heap, since a Context is large
    static const auto state = std::make_unique<State>();

    return *state;
}

[[nodiscard]] auto score_to_json(const ben_bot::eval::Score score) -> json
{
    if (not score.is_mate())
        return { { "cp", score.value } };

    const auto plies = static_cast<int>(score.ply_to_mate());

    return { { "mate", score.is_losing_mate() ? -plies : plies } };
}

[[nodiscard]] auto search(
    const Position& position,
    const size_t    depth,
    const size_t    moveTimeMs,
    const size_t    maxNodes) -> json
{
    // the search mustn't be given a position with no legal moves, so this answers for it
    if (not chess::moves::any_legal_moves(position)) {
        return {
            { "bestmove", nullptr },
            { "score", position.is_check() ? json { { "mate", 0 } } : json { { "cp", 0 } } },
            { "depth", 0 },
            { "nodes", 0 },
            { "time", 0 }
        };
    }

    ben_bot::search::Options options;

    if (depth > 0uz)
        options.depth = depth;

    if (moveTimeMs > 0uz)
        options.searchTime = std::chrono::milliseconds { moveTimeMs };

    if (maxNodes > 0uz)
        options.maxNodes = maxNodes;

    const auto results = ben_bot::search::ResultCollector::search(get_state().context, position, options);

    const auto& result = *results.finalResult;

    return {
        { "bestmove", result.pv.empty() ? json { } : json(chess::notation::to_uci(result.pv.front())) },
        { "score", score_to_json(result.score) },
        { "depth", result.depth },
        { "nodes", result.nodesSearched },
        { "time", result.duration.count() }
    };
}

// the default depth of the UCI engine's bench command (see Engine::run_bench()). CI compares this
// build's bench with the native builds', so if the two drift apart, it fails
constexpr auto BENCH_DEPTH = 8uz;

} // namespace

extern "C" {

/** Clears the transposition table & the history tables, as the UCI ``ucinewgame`` command does.
    Call this before the first search of each new game.
 */
EMSCRIPTEN_KEEPALIVE void benbot_new_game()
{
    auto& context = get_state().context;

    context.clear_transposition_table();
    context.clear_history();
}

/** Searches a position & returns the result as a JSON object.

    @param position The arguments of a UCI ``position`` command, such as ``startpos moves e2e4``.
    Give the whole game's moves, not just a FEN of the current position, so that the search can
    see repetitions. Neither the moves nor the position are checked for legality, so the page
    should only send moves that it has checked.
    @param depth The maximum depth in plies, or 0 for no limit.
    @param moveTimeMs The maximum time to search, in milliseconds, or 0 for no limit.
    @param maxNodes The maximum number of nodes to search, or 0 for no limit. The search can go a
    little past it. Unlike a time limit, a node limit plays the same way on a fast machine as on a
    slow one.

    At least one limit must be given, or the search never returns.

    @returns A JSON object: ``{"bestmove": "e7e5", "score": {"cp": 20}, "depth": 8, "nodes": 1234,
    "time": 56}``, where ``score`` is ``{"mate": n}`` instead (in plies, negative if the side to
    move is getting mated) for a forced mate. If the side to move has no legal moves, ``bestmove``
    is null & the score is ``{"mate": 0}`` for checkmate or ``{"cp": 0}`` for stalemate. If
    ``position`` can't be parsed, the object is ``{"error": "..."}``. The string stays valid until
    the next call.
 */
EMSCRIPTEN_KEEPALIVE auto benbot_search(
    const char*  position,
    const size_t depth,
    const size_t moveTimeMs,
    const size_t maxNodes) -> const char*
{
    const auto result
        = chess::uci::parse_position_options(position)
              .transform([depth, moveTimeMs, maxNodes](const Position& pos) {
                  return search(pos, depth, moveTimeMs, maxNodes);
              })
              .or_else([](const std::string& error) -> std::expected<json, std::string> {
                  return json { { "error", error } };
              });

    // the error message can quote the input, so any invalid UTF-8 in it is replaced
    auto& lastResult = get_state().lastResult;

    lastResult = result->dump(-1, ' ', false, json::error_handler_t::replace);

    return lastResult.c_str();
}

/** Runs the same searches as the UCI engine's ``bench`` command, one at a time on the calling
    thread, & returns the result as a JSON object: ``{"nodes": 561169, "time": 2014}``. As in the
    UCI engine, each position is searched by a new context, so this doesn't change the game's.

    The UCI engine searches the positions all at once on threads of their own, but the node counts
    are the same either way, so ``nodes`` should match the native bench.
 */
EMSCRIPTEN_KEEPALIVE auto benbot_bench() -> const char*
{
    using std::chrono::milliseconds;

    const auto epds = chess::notation::parse_all_epds(ben_bot::resources::get_bench_epd_text());

    std::vector<ben_bot::search::Result> results;

    results.reserve(epds.size());

    for (const auto& epd : epds) {
        ben_bot::search::Options options;

        options.depth = epd.operations.contains("depth")
                          ? util::strings::int_from_string(epd.operations.at("depth"), BENCH_DEPTH)
                          : BENCH_DEPTH;

        // on the heap, since a Context is large
        const auto context = std::make_unique<Context>();

        results.emplace_back(
            *ben_bot::search::ResultCollector::search(*context, epd.position, options).finalResult);
    }

    const auto totalNodes = std::transform_reduce(
        results.begin(), results.end(), 0uz, std::plus<void> { },
        [](const ben_bot::search::Result& result) { return result.nodesSearched; });

    const auto totalTime = std::transform_reduce(
        results.begin(), results.end(), milliseconds { 0 }, std::plus<void> { },
        [](const ben_bot::search::Result& result) { return result.duration; });

    auto& lastResult = get_state().lastResult;

    lastResult = json { { "nodes", totalNodes }, { "time", totalTime.count() } }.dump();

    return lastResult.c_str();
}

} // extern "C"
