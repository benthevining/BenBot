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
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <span>
#include <utility>
#include <vector>

inline constexpr auto TAGS { "[search][CurrLine][Refutations]" };

using ben_bot::search::Result;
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

struct SearchOutput final {
    std::vector<Move> rootMoves;

    std::vector<std::vector<Move>> currLines;

    size_t numRefutations { 0uz };

    size_t numResults { 0uz };
};

// runs a search to SEARCH_DEPTH with the given flags & collects what the callbacks receive. Each
// iteration's refutations are reported before that iteration's result, so they're checked when
// the result comes in: each refuted move must be a legal move that isn't the best move, & each
// refutation must be a legal line after it
[[nodiscard]] auto run_search(
    const Position& position, const bool showCurrLine, const bool showRefutations)
    -> SearchOutput
{
    SearchOutput output;

    // the moves refuted in the current iteration, & their refutations
    std::vector<std::pair<Move, std::vector<Move>>> pendingRefutations;

    auto check_refutations = [&position, &pendingRefutations, &output](const Result& result) {
        ++output.numResults;

        for (const auto& [move, refutation] : pendingRefutations) {
            REQUIRE(move != result.best_move());
            REQUIRE(std::ranges::contains(chess::moves::generate(position), move));
            REQUIRE(not refutation.empty());

            require_legal_line(after_move(position, move), refutation);
        }

        pendingRefutations.clear();
    };

    ben_bot::search::Context ctx {
        ben_bot::search::Callbacks {
            .onSearchStart    = { },
            .onSearchComplete = check_refutations,
            .onIteration      = check_refutations,
            .onRootMove       = [&output](const Move move, [[maybe_unused]] const size_t idx) { output.rootMoves.emplace_back(move); },
            .onCurrLine = [&output](const std::span<const Move> line) { output.currLines.emplace_back(line.begin(), line.end()); },
            .onRefutation = [&pendingRefutations, &output](const Move move, const std::span<const Move> line) {
                ++output.numRefutations;
                pendingRefutations.emplace_back(move, std::vector<Move> { line.begin(), line.end() }); } }
    };

    ctx.set_position(position);

    ben_bot::search::Options options;
    options.depth           = SEARCH_DEPTH;
    options.showCurrLine    = showCurrLine;
    options.showRefutations = showRefutations;

    ctx.set_options(options);

    // the setters above abort any in-progress search, so clear that before searching
    ctx.reset_abort();

    ctx.search();

    return output;
}

} // namespace

TEST_CASE("Search - current line & refutations aren't reported by default", TAGS)
{
    const auto output = run_search(Position { }, false, false);

    REQUIRE(not output.rootMoves.empty());
    REQUIRE(output.currLines.empty());
    REQUIRE(output.numRefutations == 0uz);
}

TEST_CASE("Search - current line starts with the root move being searched", TAGS)
{
    const Position position { };

    const auto output = run_search(position, true, false);

    REQUIRE(output.numRefutations == 0uz);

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
    const auto output = run_search(Position { }, false, true);

    REQUIRE(output.currLines.empty());

    // the refutations are checked as each iteration's result comes in
    REQUIRE(output.numResults > 0uz);
    REQUIRE(output.numRefutations > 0uz);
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
