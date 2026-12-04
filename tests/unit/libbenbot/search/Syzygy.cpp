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
#include <cstddef>
#include <libbenbot/search/Callbacks.hpp>
#include <libbenbot/search/Context.hpp>
#include <libbenbot/search/Options.hpp>
#include <libbenbot/search/Result.hpp>
#include <libbenbot/tablebases/Syzygy.hpp>
#include <libchess/notation/FEN.hpp>
#include <libchess/notation/UCI.hpp>
#include <optional>
#include <string_view>

inline constexpr auto TAGS { "[search][syzygy]" };

using ben_bot::search::Result;
using std::size_t;

namespace syzygy = ben_bot::syzygy;

namespace {

// searches the position to the given depth with the 3-piece tablebases loaded, & returns the
// final result
[[nodiscard]] auto search_with_tablebases(
    const std::string_view fen, const size_t depth, const size_t probeLimit = 7uz,
    const size_t numThreads = 1uz, const std::string_view searchMove = { })
    -> Result
{
    const auto position = chess::notation::from_fen(fen).value();

    std::optional<Result> finalResult;

    ben_bot::search::Context ctx {
        ben_bot::search::Callbacks {
            .onSearchStart    = { },
            .onSearchComplete = [&finalResult](const Result& result) { finalResult = result; },
            .onIteration = { },
            .onRootMove  = { } }
    };

    REQUIRE(ctx.load_tablebases(BENBOT_SYZYGY_TEST_DIR) == 3uz);

    ctx.set_num_threads(numThreads);

    ctx.set_position(position);

    ben_bot::search::Options options;
    options.depth            = depth;
    options.syzygyProbeLimit = probeLimit;

    if (not searchMove.empty())
        options.movesToSearch.push_back(chess::notation::from_uci(position, searchMove).value());

    ctx.set_options(options);

    // the setters above abort any in-progress search, so clear that before searching
    ctx.reset_abort();

    ctx.search();

    syzygy::init("");

    REQUIRE(finalResult.has_value());

    return *finalResult;
}

} // namespace

// the tablebases are only probed in the search just after a capture or pawn move (Fathom only
// probes positions with a halfmove clock of 0), so these start with 4 pieces & a capture that
// leaves 3
TEST_CASE("Search - Syzygy tablebases", TAGS)
{
    // the rook can take the knight, leaving KRvK
    static constexpr std::string_view fen { "8/8/8/n3k3/8/8/8/R3K3 w - - 0 1" };

    SECTION("Taking the knight is scored as a tablebase win")
    {
        const auto result = search_with_tablebases(fen, 6uz);

        REQUIRE(result.tbHits > 0uz);
        REQUIRE(result.score.is_tb_win());
        REQUIRE(not result.pv.empty());

        const auto position = chess::notation::from_fen(fen).value();

        REQUIRE(result.pv.front() == chess::notation::from_uci(position, "a1a5").value());
    }

    SECTION("Helper threads probe the tablebases too")
    {
        const auto result = search_with_tablebases(fen, 8uz, 7uz, 4uz);

        REQUIRE(result.tbHits > 0uz);
        REQUIRE(result.score.is_tb_win());
    }

    SECTION("Without the tablebases, the win isn't found at this depth")
    {
        const auto result = search_with_tablebases(fen, 6uz, 0uz);

        REQUIRE(result.tbHits == 0uz);
        REQUIRE(not result.score.is_decisive());
    }

    SECTION("Taking the last piece is scored as a draw")
    {
        // the white king must take the black pawn, leaving KBvK, but the eval would
        // still think white was a piece up
        const auto result = search_with_tablebases("8/8/8/5k2/8/8/1p6/K1B5 w - - 0 1", 6uz);

        REQUIRE(result.tbHits > 0uz);
        REQUIRE(result.score.value == 0);
    }
}

// with the root in the tablebases, only the moves that keep the best result are searched
TEST_CASE("Search - Syzygy root move filtering", TAGS)
{
    const auto fen = GENERATE(
        // moving the queen next to the black king throws away the win
        std::string_view { "8/8/8/8/3k4/8/4Q3/K7 w - - 0 1" },
        // under-promoting to a bishop or knight only draws
        std::string_view { "8/4P3/8/8/8/8/k7/4K3 w - - 0 1" },
        std::string_view { "8/8/8/4k3/8/8/8/R3K3 w - - 0 1" },
        // the losing side
        std::string_view { "8/8/8/4k3/8/8/8/R3K3 b - - 0 1" },
        // without the tablebases, a depth 6 search pushes the pawn, which only draws
        std::string_view { "5k2/8/8/8/8/8/5PK1/8 w - - 0 1" },
        // without the tablebases, a depth 6 search plays Kc8, which loses
        std::string_view { "8/2k5/8/8/8/8/K2P4/8 b - - 0 1" });

    CAPTURE(fen);

    const auto result = search_with_tablebases(fen, 6uz);

    // every root move is probed
    REQUIRE(result.tbHits > 0uz);
    REQUIRE(not result.pv.empty());

    REQUIRE(syzygy::init(BENBOT_SYZYGY_TEST_DIR) == 3uz);

    const auto position = chess::notation::from_fen(fen).value();
    const auto ranking  = syzygy::rank_root_moves(position, true);

    syzygy::init("");

    REQUIRE(ranking.has_value());

    const auto ranked = std::ranges::find(ranking->moves, result.pv.front(), &syzygy::RankedMove::move);

    REQUIRE(ranked != ranking->moves.end());
    REQUIRE(ranked->rank == ranking->moves.front().rank);
}

TEST_CASE("Search - Syzygy root move filtering keeps searchmoves", TAGS)
{
    // this move throws away the win, but it's the only one we're asked to search
    const auto result = search_with_tablebases("8/8/8/8/3k4/8/4Q3/K7 w - - 0 1", 4uz, 7uz, 1uz, "e2e3");

    REQUIRE(not result.pv.empty());

    const auto position = chess::notation::from_fen("8/8/8/8/3k4/8/4Q3/K7 w - - 0 1").value();

    REQUIRE(result.pv.front() == chess::notation::from_uci(position, "e2e3").value());
}
