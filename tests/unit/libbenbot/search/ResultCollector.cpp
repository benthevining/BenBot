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
#include <libbenbot/search/Context.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>

inline constexpr auto TAGS { "[search][ResultCollector]" };

using ben_bot::search::ResultCollector;

TEST_CASE("Result collector - collects each iteration's result", TAGS)
{
    ben_bot::search::Options options;
    options.depth = 6uz;

    const auto results = ResultCollector::search(chess::game::Position { }, options);

    // the last iteration is only reported as the final result. Iterative deepening starts at depth 3
    REQUIRE(results.iterations.size() == 3uz);

    for (auto idx = 0uz; idx < results.iterations.size(); ++idx)
        REQUIRE(results.iterations.at(idx).depth == idx + 3uz);

    REQUIRE(results.finalResult.has_value());
    REQUIRE(results.finalResult->depth == 6uz);
    REQUIRE(results.latest_result() == &(*results.finalResult));

    // every root move reported is a legal move from the starting position
    REQUIRE(not results.rootMoves.empty());

    const auto legalMoves = chess::moves::generate(chess::game::Position { });

    for (const auto move : results.rootMoves)
        REQUIRE(std::ranges::contains(legalMoves, move));

    REQUIRE(results.currLines.empty());
    REQUIRE(results.refutations.empty());
}

TEST_CASE("Result collector - results are cleared when a new search starts", TAGS)
{
    ResultCollector results;

    REQUIRE(results.latest_result() == nullptr);

    ben_bot::search::Context ctx { results.make_callbacks() };

    ben_bot::search::Options options;

    for (const auto depth : { 5uz, 4uz }) {
        options.depth = depth;

        ctx.set_options(options);

        // the setter above aborts any in-progress search, so clear that before searching
        ctx.reset_abort();

        ctx.search();

        // iterative deepening starts at depth 3
        REQUIRE(results.iterations.size() == depth - 3uz);
        REQUIRE(results.finalResult.has_value());
        REQUIRE(results.finalResult->depth == depth);
    }
}
