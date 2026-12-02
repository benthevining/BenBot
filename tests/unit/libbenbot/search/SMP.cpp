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
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstddef>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/Context.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/Thread.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/FEN.hpp>
#include <optional>

inline constexpr auto TAGS { "[search][SMP]" };

using ben_bot::search::Result;
using std::size_t;

namespace notation = chess::notation;

namespace {

inline constexpr auto NUM_THREADS { 4uz };

// searches the position with several threads, & returns the final result
[[nodiscard]] auto search_with_threads(
    const chess::game::Position&    position,
    const ben_bot::search::Options& options,
    const size_t                    numThreads)
    -> std::optional<Result>
{
    std::optional<Result> finalResult;

    ben_bot::search::Context ctx {
        ben_bot::search::Callbacks {
            .onSearchStart    = { },
            .onSearchComplete = [&finalResult](const Result& result) { finalResult = result; },
            .onIteration = { },
            .onRootMove  = { } }
    };

    ctx.set_num_threads(numThreads);
    ctx.set_position(position);
    ctx.set_options(options);

    // the setters above abort any in-progress search, so clear that before searching
    ctx.reset_abort();

    ctx.search();

    return finalResult;
}

[[nodiscard]] auto search_with_threads(
    const chess::game::Position& position, const size_t depth, const size_t numThreads)
    -> std::optional<Result>
{
    ben_bot::search::Options options;
    options.depth = depth;

    return search_with_threads(position, options, numThreads);
}

// a search without a depth limit, so that the final result may come from a helper
[[nodiscard]] auto search_for_time_with_threads(
    const chess::game::Position& position, const std::chrono::milliseconds time, const size_t numThreads)
    -> std::optional<Result>
{
    ben_bot::search::Options options;
    options.searchTime = time;

    return search_with_threads(position, options, numThreads);
}

// checks that every move in the PV is legal in the position it's played from
void require_legal_pv(chess::game::Position position, const Result& result)
{
    REQUIRE(not result.pv.empty());

    for (const auto move : result.pv) {
        REQUIRE(std::ranges::contains(chess::moves::generate(position), move));

        position.make_move(move);
    }
}

} // namespace

TEST_CASE("Search with helper threads - the best move & PV are legal", TAGS)
{
    const chess::game::Position position { };

    const auto result = search_with_threads(position, 8uz, NUM_THREADS);

    REQUIRE(result.has_value());
    REQUIRE(result->depth == 8uz);

    require_legal_pv(position, *result);
}

TEST_CASE("Search with helper threads - a timed search's best move & PV are legal", TAGS)
{
    const chess::game::Position position { };

    // the result may be a helper's, which also has to be legal
    for (auto i = 0uz; i < 5uz; ++i) {
        const auto result = search_for_time_with_threads(position, std::chrono::milliseconds { 200 }, NUM_THREADS);

        REQUIRE(result.has_value());
        REQUIRE(result->depth > 0uz);

        require_legal_pv(position, *result);
    }
}

TEST_CASE("Search with helper threads - mates are still found", TAGS)
{
    // Rd8# is mate in 1
    const auto position = notation::from_fen("6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1").value();

    const auto result = search_with_threads(position, 4uz, NUM_THREADS);

    REQUIRE(result.has_value());
    REQUIRE(result->score.is_winning_mate());
    REQUIRE(result->score.ply_to_mate() == 1uz);

    // without a depth limit, a helper's result can be chosen instead, which mustn't lose the mate
    const auto timedResult = search_for_time_with_threads(position, std::chrono::milliseconds { 200 }, NUM_THREADS);

    REQUIRE(timedResult.has_value());
    REQUIRE(timedResult->score.is_winning_mate());
    REQUIRE(timedResult->score.ply_to_mate() == 1uz);
    REQUIRE(timedResult->best_move() == result->best_move());
}

TEST_CASE("Search with helper threads - aborting an infinite search", TAGS)
{
    ben_bot::search::Thread thread;

    thread.context.set_num_threads(NUM_THREADS);

    ben_bot::search::Options options;
    options.infinite = true;

    thread.context.set_options(options);

    thread.start();

    REQUIRE(thread.context.in_progress());

    thread.context.abort();
    thread.context.wait();

    REQUIRE(not thread.context.in_progress());
}

TEST_CASE("Search with helper threads - changing the number of threads between searches", TAGS)
{
    ben_bot::search::Context ctx;

    ben_bot::search::Options options;
    options.depth = 3uz;

    for (auto i = 0uz; i < 50uz; ++i) {
        const auto numThreads = (i % 8uz) + 1uz;

        ctx.set_num_threads(numThreads);

        REQUIRE(ctx.get_num_threads() == numThreads);

        ctx.set_options(options);
        ctx.reset_abort();
        ctx.search();
    }
}
