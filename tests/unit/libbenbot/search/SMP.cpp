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

// searches the position to the given depth with several threads, & returns the final result
[[nodiscard]] auto search_with_threads(
    const chess::game::Position& position, const size_t depth, const size_t numThreads)
    -> std::optional<Result>
{
    std::optional<Result> finalResult;

    ben_bot::search::Context ctx {
        ben_bot::search::Callbacks {
            .onSearchStart    = { },
            .onSearchComplete = [&finalResult](const Result& result) { finalResult = result; },
            .onIteration  = { },
            .onRootMove   = { },
            .onCurrLine   = { },
            .onRefutation = { } }
    };

    ctx.set_num_threads(numThreads);
    ctx.set_position(position);

    ben_bot::search::Options options;
    options.depth = depth;

    ctx.set_options(options);

    // the setters above abort any in-progress search, so clear that before searching
    ctx.reset_abort();

    ctx.search();

    return finalResult;
}

} // namespace

TEST_CASE("Search with helper threads - the best move & PV are legal", TAGS)
{
    const chess::game::Position position { };

    const auto result = search_with_threads(position, 8uz, NUM_THREADS);

    REQUIRE(result.has_value());
    REQUIRE(result->depth == 8uz);
    REQUIRE(not result->pv.empty());

    // every move in the PV must be legal in the position it's played from
    auto pos = position;

    for (const auto move : result->pv) {
        REQUIRE(std::ranges::contains(chess::moves::generate(pos), move));

        pos.make_move(move);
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
