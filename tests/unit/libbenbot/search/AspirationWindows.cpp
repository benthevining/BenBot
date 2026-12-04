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
#include <catch2/generators/catch_generators.hpp>
#include <chrono>
#include <cstddef>
#include <libbenbot/eval/Score.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/FEN.hpp>
#include <string_view>

inline constexpr auto TAGS { "[search][AspirationWindows]" };

using ben_bot::search::Result;
using std::size_t;

namespace notation = chess::notation;

// Searches deep enough for the aspiration window to kick in (which happens after depth 6),
// including a position where the score swings between iterations. Every completed
// iteration must report a legal, non-empty PV, and a score that isn't a window bound left over
// from a failed search.
TEST_CASE("Search - aspiration windows report valid results", TAGS)
{
    const auto fen = GENERATE(
        // starting position
        std::string_view { "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1" },
        // pawn endgame, where the score swings between iterations
        std::string_view { "8/k7/3p4/p2P1p2/P2P1P2/8/8/K7 w - - 0 1" });

    CAPTURE(fen);

    const auto rootPosition = notation::from_fen(fen).value();

    const auto check_result = [&rootPosition](const Result& result) {
        CAPTURE(result.depth);

        REQUIRE(not result.pv.empty());

        if (not result.score.is_mate()) {
            REQUIRE(result.score.value > -ben_bot::eval::MAX);
            REQUIRE(result.score.value < ben_bot::eval::MAX);
        }

        auto position = rootPosition;

        for (const auto move : result.pv) {
            const auto legalMoves = chess::moves::generate(position);

            REQUIRE(std::ranges::contains(legalMoves, move));

            position.make_move(move);
        }
    };

    ben_bot::search::Options options;
    options.depth = 9uz;

    const auto results = ben_bot::search::ResultCollector::search(rootPosition, options);

    for (const auto& result : results.iterations)
        check_result(result);

    REQUIRE(results.finalResult.has_value());

    check_result(*results.finalResult);

    // make sure we searched past the aspiration window's minimum depth (iterative deepening
    // starts at depth 3, so 7 iterations go up to depth 9)
    REQUIRE(results.iterations.size() + 1uz >= 7uz);
}

// With no delay, every aspiration window fail is reported as a bound: fail highs as lower bounds
// with the move that failed high, & fail lows as upper bounds. Completed iterations are exact
TEST_CASE("Search - aspiration window fails are reported as bounds", TAGS)
{
    // a pawn endgame, where the score swings between iterations
    const auto rootPosition = notation::from_fen("8/k7/3p4/p2P1p2/P2P1P2/8/8/K7 w - - 0 1").value();

    ben_bot::search::Options options;
    options.depth                 = 14uz;
    options.windowFailReportDelay = std::chrono::milliseconds { 0 };

    const auto results = ben_bot::search::ResultCollector::search(rootPosition, options);

    REQUIRE(not results.windowFails.empty());

    for (const auto& result : results.windowFails) {
        CAPTURE(result.depth);

        REQUIRE(result.bound != Result::Bound::Exact);

        const auto info = result.to_libchess(false);

        REQUIRE(info.score.lowerBound == (result.bound == Result::Bound::Lower));
        REQUIRE(info.score.upperBound == (result.bound == Result::Bound::Upper));

        if (result.bound == Result::Bound::Lower) {
            REQUIRE(not result.pv.empty());

            auto position = rootPosition;

            for (const auto move : result.pv) {
                REQUIRE(std::ranges::contains(chess::moves::generate(position), move));

                position.make_move(move);
            }
        }
    }

    for (const auto& result : results.iterations) {
        REQUIRE(result.bound == Result::Bound::Exact);

        const auto info = result.to_libchess(false);

        REQUIRE(not info.score.lowerBound);
        REQUIRE(not info.score.upperBound);
    }
}

// a search that ends before the report delay doesn't report its aspiration window fails
TEST_CASE("Search - aspiration window fails aren't reported before the delay", TAGS)
{
    const auto rootPosition = notation::from_fen("8/k7/3p4/p2P1p2/P2P1P2/8/8/K7 w - - 0 1").value();

    ben_bot::search::Options options;
    options.depth                 = 14uz;
    options.windowFailReportDelay = std::chrono::hours { 1 };

    const auto results = ben_bot::search::ResultCollector::search(rootPosition, options);

    REQUIRE(results.windowFails.empty());
}
