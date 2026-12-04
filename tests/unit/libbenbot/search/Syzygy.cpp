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
    const size_t numThreads = 1uz)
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
