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
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/ResultCollector.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <span>
#include <vector>

inline constexpr auto TAGS { "[search][CurrLine][Refutations]" };

using ben_bot::search::ResultCollector;
using chess::game::Position;
using chess::moves::Move;
using std::size_t;

namespace {

inline constexpr auto SEARCH_DEPTH { 5uz };

// requires that each move in the line is legal, when played in order from the given position
void require_legal_line(Position position, const std::span<const Move> line)
{
    for (const auto move : line) {
        REQUIRE(std::ranges::contains(chess::moves::generate(position), move));

        position.make_move(move);
    }
}

// runs a search to SEARCH_DEPTH with the given flags & collects what it reports
[[nodiscard]] auto run_search(
    const Position& position, const bool showCurrLine, const bool showRefutations)
    -> ResultCollector
{
    ben_bot::search::Options options;
    options.depth           = SEARCH_DEPTH;
    options.showCurrLine    = showCurrLine;
    options.showRefutations = showRefutations;

    return ResultCollector::search(position, options);
}

} // namespace

TEST_CASE("Search - current line & refutations aren't reported by default", TAGS)
{
    const auto output = run_search(Position { }, false, false);

    REQUIRE(not output.rootMoves.empty());
    REQUIRE(output.currLines.empty());
    REQUIRE(output.refutations.empty());
}

TEST_CASE("Search - current line starts with the root move being searched", TAGS)
{
    const Position position { };

    const auto output = run_search(position, true, false);

    REQUIRE(output.refutations.empty());

    // the current line is reported right after each root move
    REQUIRE(output.currLines.size() == output.rootMoves.size());

    auto longestLine { 0uz };

    for (auto idx = 0uz; idx < output.currLines.size(); ++idx) {
        const auto& line = output.currLines.at(idx);

        REQUIRE(not line.empty());
        REQUIRE(line.size() <= SEARCH_DEPTH);
        REQUIRE(line.front() == output.rootMoves.at(idx));

        require_legal_line(position, line);

        longestLine = std::max(longestLine, line.size());
    }

    // the deeper iterations should know more of the line than just the root move
    REQUIRE(longestLine > 1uz);
}

TEST_CASE("Search - refutations are reported for the moves that aren't best", TAGS)
{
    // this needs a position where the moves are close: when a move loses a lot of material,
    // the reply is often pruned before any move is searched, so no refutation is known
    const Position position { };

    const auto output = run_search(position, false, true);

    REQUIRE(output.currLines.empty());
    REQUIRE(not output.refutations.empty());

    // each refuted move must be a legal move that isn't the best move of the iteration it was
    // reported with, & each refutation must be a legal line after it
    for (const auto& refutation : output.refutations) {
        REQUIRE(refutation.move != output.get_result(refutation).best_move());
        REQUIRE(std::ranges::contains(chess::moves::generate(position), refutation.move));
        REQUIRE(not refutation.line.empty());

        require_legal_line(after_move(position, refutation.move), refutation.line);
    }
}

TEST_CASE("Search - the show line flags are saved with the options", TAGS)
{
    const Position position { };

    ben_bot::search::Options options;
    options.showCurrLine    = true;
    options.showRefutations = true;

    const auto restored = ben_bot::search::Options::from_string(options.to_string(), position);

    REQUIRE(restored.showCurrLine);
    REQUIRE(restored.showRefutations);

    const auto defaults = ben_bot::search::Options::from_string(
        ben_bot::search::Options { }.to_string(), position);

    REQUIRE(not defaults.showCurrLine);
    REQUIRE(not defaults.showRefutations);
}
