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
#include <cstddef>
#include <libbenbot/search/Constants.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/FEN.hpp>
#include <string_view>

inline constexpr auto TAGS { "[search][searchmoves]" };

using std::size_t;

namespace notation = chess::notation;

namespace {

// runs a search to the given depth & returns the depth that the search reports when it's done
[[nodiscard]] auto get_searched_depth(
    const chess::game::Position& position, const std::string_view searchMove, const size_t depth) -> size_t
{
    ben_bot::search::Options options;
    options.depth = depth;

    if (not searchMove.empty())
        options.movesToSearch.push_back(notation::from_alg(position, searchMove).value());

    const auto results = ben_bot::search::ResultCollector::search(position, options);

    REQUIRE(results.finalResult.has_value());

    return results.finalResult->depth;
}

} // namespace

TEST_CASE("Search - searchmoves with 1 move searches to the requested depth", TAGS)
{
    // the starting position has 20 legal moves
    REQUIRE(get_searched_depth(chess::game::Position { }, "e4", 6uz) == 6uz);
}

TEST_CASE("Search - only 1 legal move stops after the first iteration", TAGS)
{
    // white is in check from the rook, & Kxa2 is the only legal move
    const auto position = notation::from_fen("8/8/8/8/8/8/r7/K1k5 w - - 0 1").value();

    // the first iteration is the only one searched
    REQUIRE(get_searched_depth(position, { }, 6uz) == ben_bot::search::MIN_ITERATION_DEPTH);
}
