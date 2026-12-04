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

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <libbenbot/search/Constants.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libchess/notation/FEN.hpp>

inline constexpr auto TAGS { "[search][depth]" };

TEST_CASE("Search - never searches deeper than MAX_DEPTH", TAGS)
{
    // White is mated in 1 & has 3 legal moves, so each iteration only searches a few
    // nodes, and a search with no depth limit would keep going far past MAX_PLY
    const auto position = chess::notation::from_fen("8/K3q1p1/4k2p/7P/1p1n4/8/8/5q2 w - - 4 63").value();

    ben_bot::search::Options options;
    options.depth = 1000uz;

    // so that this test fails instead of taking forever if an iteration gets too deep
    options.searchTime = std::chrono::seconds { 10 };

    const auto results = ben_bot::search::ResultCollector::search(position, options);

    REQUIRE(results.finalResult.has_value());
    REQUIRE(results.finalResult->depth == ben_bot::search::MAX_DEPTH);

    for (const auto& iteration : results.iterations)
        REQUIRE(iteration.depth < ben_bot::search::MAX_DEPTH);
}
