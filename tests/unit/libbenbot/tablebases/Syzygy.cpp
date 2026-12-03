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
#include <libbenbot/tablebases/Syzygy.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/FEN.hpp>
#include <libchess/notation/UCI.hpp>
#include <string_view>

inline constexpr auto TAGS { "[tablebases][syzygy]" };

namespace syzygy   = ben_bot::syzygy;
namespace notation = chess::notation;

using syzygy::WDL;

namespace {

// loads the 3-piece tablebases in tests/unit/libbenbot/tablebases/syzygy, & unloads them when it
// goes out of scope, so that the other tests don't see them
struct LoadedTablebases final {
    LoadedTablebases() { REQUIRE(syzygy::init(BENBOT_SYZYGY_TEST_DIR) == 3uz); }

    ~LoadedTablebases() { syzygy::init(""); }

    LoadedTablebases(const LoadedTablebases&)            = delete;
    LoadedTablebases& operator=(const LoadedTablebases&) = delete;
    LoadedTablebases(LoadedTablebases&&)                 = delete;
    LoadedTablebases& operator=(LoadedTablebases&&)      = delete;
};

[[nodiscard]] auto probe(const std::string_view fen)
{
    return syzygy::probe_wdl(notation::from_fen(fen).value());
}

[[nodiscard]] auto rank_of(const syzygy::RootRanking& ranking, const chess::game::Position& position, const std::string_view uciMove)
    -> int
{
    const auto move = notation::from_uci(position, uciMove).value();

    const auto found = std::ranges::find(ranking.moves, move, &syzygy::RankedMove::move);

    REQUIRE(found != ranking.moves.end());

    return found->rank;
}

} // namespace

TEST_CASE("Syzygy - an empty path loads no tablebases", TAGS)
{
    REQUIRE(syzygy::init("") == 0uz);
    REQUIRE(syzygy::largest() == 0uz);

    REQUIRE(syzygy::init("<empty>") == 0uz);
    REQUIRE(syzygy::largest() == 0uz);
}

TEST_CASE("Syzygy - a directory with no tablebase files loads none", TAGS)
{
    REQUIRE(syzygy::init("/this/directory/does/not/exist") == 0uz);
    REQUIRE(syzygy::largest() == 0uz);

    syzygy::init("");
}

TEST_CASE("Syzygy - WDL probes", TAGS)
{
    const LoadedTablebases tablebases;

    SECTION("KQvK")
    {
        REQUIRE(probe("4k3/8/8/8/8/8/8/4K2Q w - - 0 1") == WDL::Win);
        REQUIRE(probe("4k3/8/8/8/8/8/8/3QK3 b - - 0 1") == WDL::Loss);
    }

    SECTION("KRvK")
    {
        REQUIRE(probe("8/8/8/4k3/8/8/8/R3K3 w - - 0 1") == WDL::Win);
        REQUIRE(probe("8/8/8/4k3/8/8/8/R3K3 b - - 0 1") == WDL::Loss);
    }

    SECTION("KPvK")
    {
        // the defending king is in front of a rook pawn
        REQUIRE(probe("k7/8/8/8/8/8/P7/K7 w - - 0 1") == WDL::Draw);

        // the attacking king is on the 6th rank in front of its pawn
        REQUIRE(probe("4k3/8/4K3/4P3/8/8/8/8 w - - 0 1") == WDL::Win);
        REQUIRE(probe("4k3/8/4K3/4P3/8/8/8/8 b - - 0 1") == WDL::Loss);
    }

    SECTION("KBvK & KNvK")
    {
        REQUIRE(probe("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1") == WDL::Draw);
        REQUIRE(probe("4k3/8/8/8/8/8/8/1N2K3 b - - 0 1") == WDL::Draw);
    }

    SECTION("The side to move can capture the last piece")
    {
        REQUIRE(probe("8/8/8/8/8/8/3kQ3/K7 b - - 0 1") == WDL::Draw);
    }

    SECTION("No probe with castling rights")
    {
        REQUIRE(not probe("4k3/8/8/8/8/8/8/4K2R w K - 0 1").has_value());
    }

    SECTION("No probe unless the halfmove clock is 0")
    {
        REQUIRE(not probe("4k3/8/8/8/8/8/8/4K2Q w - - 5 10").has_value());
    }

    SECTION("No probe with more pieces than the tablebases cover")
    {
        REQUIRE(not probe("4k3/8/8/8/8/8/8/R3K2R w - - 0 1").has_value());
        REQUIRE(not syzygy::probe_wdl(chess::game::Position { }).has_value());
    }
}

TEST_CASE("Syzygy - no probes without tablebases", TAGS)
{
    syzygy::init("");

    const auto position = notation::from_fen("4k3/8/8/8/8/8/8/4K2Q w - - 0 1").value();

    REQUIRE(not syzygy::probe_wdl(position).has_value());
    REQUIRE(not syzygy::rank_root_moves(position, true).has_value());
}

TEST_CASE("Syzygy - root move ranking", TAGS)
{
    const LoadedTablebases tablebases;

    SECTION("KQvK - moving the queen next to the king throws away the win")
    {
        const auto position = notation::from_fen("8/8/8/8/3k4/8/4Q3/K7 w - - 0 1").value();

        const auto ranking = syzygy::rank_root_moves(position, true);

        REQUIRE(ranking.has_value());
        REQUIRE(ranking->usedDTZ);
        REQUIRE(ranking->moves.size() == chess::moves::generate(position).size());

        REQUIRE(std::ranges::is_sorted(ranking->moves, std::ranges::greater { }, &syzygy::RankedMove::rank));

        REQUIRE(ranking->moves.front().rank == 1000);

        REQUIRE(rank_of(*ranking, position, "e2e3") == 0);
        REQUIRE(rank_of(*ranking, position, "e2d3") == 0);
        REQUIRE(rank_of(*ranking, position, "e2e7") == 1000);
    }

    SECTION("KPvK - promotions")
    {
        const auto position = notation::from_fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1").value();

        const auto ranking = syzygy::rank_root_moves(position, true);

        REQUIRE(ranking.has_value());
        REQUIRE(ranking->moves.size() == chess::moves::generate(position).size());

        REQUIRE(rank_of(*ranking, position, "e7e8q") == 1000);
        REQUIRE(rank_of(*ranking, position, "e7e8r") == 1000);
        REQUIRE(rank_of(*ranking, position, "e7e8b") == 0);
        REQUIRE(rank_of(*ranking, position, "e7e8n") == 0);
    }

    SECTION("KPvK - a drawn position has no winning moves")
    {
        const auto position = notation::from_fen("k7/8/8/8/8/8/P7/K7 w - - 0 1").value();

        const auto ranking = syzygy::rank_root_moves(position, true);

        REQUIRE(ranking.has_value());
        REQUIRE(ranking->moves.front().rank == 0);
    }

    SECTION("A losing position")
    {
        const auto position = notation::from_fen("8/8/8/4k3/8/8/8/R3K3 b - - 0 1").value();

        const auto ranking = syzygy::rank_root_moves(position, true);

        REQUIRE(ranking.has_value());
        REQUIRE(ranking->moves.front().rank < 0);
    }

    SECTION("The halfmove clock doesn't have to be 0")
    {
        const auto position = notation::from_fen("8/8/8/8/3k4/8/4Q3/K7 w - - 10 40").value();

        const auto ranking = syzygy::rank_root_moves(position, true);

        REQUIRE(ranking.has_value());
        REQUIRE(ranking->moves.front().rank == 1000);
    }

    SECTION("No ranking with castling rights")
    {
        const auto position = notation::from_fen("4k3/8/8/8/8/8/8/4K2R w K - 0 1").value();

        REQUIRE(not syzygy::rank_root_moves(position, true).has_value());
    }

    SECTION("No ranking when there are no legal moves")
    {
        // black is checkmated
        const auto position = notation::from_fen("k7/1Q6/1K6/8/8/8/8/8 b - - 0 1").value();

        REQUIRE(not syzygy::rank_root_moves(position, true).has_value());
    }
}
