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
#include <libbenbot/data-structures/CorrectionHistory.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/notation/FEN.hpp>
#include <memory>

inline constexpr auto TAGS { "[data-structures][CorrectionHistory]" };

using ben_bot::CorrectionHistory;

namespace {

constexpr auto MAX { CorrectionHistory::MAX_CORRECTION };

// the table is 64 KiB, so it's kept off the stack like in the search
[[nodiscard]] auto make_table() -> std::unique_ptr<CorrectionHistory>
{
    return std::make_unique<CorrectionHistory>();
}

} // namespace

TEST_CASE("CorrectionHistory - starts empty", TAGS)
{
    const auto table = make_table();

    for (const auto hash : { UINT64_C(0), UINT64_C(1), UINT64_C(0xDEADBEEF), UINT64_MAX }) {
        REQUIRE(table->get(true, hash) == 0);
        REQUIRE(table->get(false, hash) == 0);
    }
}

TEST_CASE("CorrectionHistory - repeated updates converge to the difference", TAGS)
{
    const auto table = make_table();

    static constexpr auto hash { UINT64_C(12345) };

    for (auto i = 0; i < 1000; ++i) {
        table->update(true, hash, 40, 20);
        table->update(false, hash, -25, 20);
    }

    // the averaging rounds towards 0, so it may stop just short
    REQUIRE(table->get(true, hash) >= 39);
    REQUIRE(table->get(true, hash) <= 40);

    REQUIRE(table->get(false, hash) <= -24);
    REQUIRE(table->get(false, hash) >= -25);
}

TEST_CASE("CorrectionHistory - corrections never go past the limit", TAGS)
{
    const auto table = make_table();

    static constexpr auto hash { UINT64_C(987654321) };

    for (auto i = 0; i < 1000; ++i) {
        table->update(true, hash, 10'000, 100);
        table->update(false, hash, -10'000, 100);

        REQUIRE(table->get(true, hash) <= MAX);
        REQUIRE(table->get(false, hash) >= -MAX);
    }

    // the averaging rounds towards 0, so it may stop just short
    REQUIRE(table->get(true, hash) >= MAX - 1);
    REQUIRE(table->get(false, hash) <= -(MAX - 1));
}

TEST_CASE("CorrectionHistory - deeper searches move the correction further", TAGS)
{
    const auto shallow = make_table();
    const auto deep    = make_table();

    static constexpr auto hash { UINT64_C(42) };

    for (auto i = 0; i < 10; ++i) {
        shallow->update(true, hash, 50, 1);
        deep->update(true, hash, 50, 10);
    }

    REQUIRE(shallow->get(true, hash) > 0);
    REQUIRE(deep->get(true, hash) > shallow->get(true, hash));
}

TEST_CASE("CorrectionHistory - sides & pawn structures are stored separately", TAGS)
{
    const auto table = make_table();

    const auto startPos = chess::game::Position { };

    const auto otherPawns = chess::notation::from_fen(
        "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1")
                                .value();

    REQUIRE(startPos.pawnHash != otherPawns.pawnHash);

    for (auto i = 0; i < 100; ++i)
        table->update(true, startPos.pawnHash, 30, 10);

    REQUIRE(table->get(true, startPos.pawnHash) > 0);
    REQUIRE(table->get(false, startPos.pawnHash) == 0);
    REQUIRE(table->get(true, otherPawns.pawnHash) == 0);
}

TEST_CASE("CorrectionHistory - clear() resets every entry", TAGS)
{
    const auto table = make_table();

    static constexpr auto hash { UINT64_C(777) };

    for (auto i = 0; i < 100; ++i)
        table->update(true, hash, 30, 10);

    REQUIRE(table->get(true, hash) != 0);

    table->clear();

    REQUIRE(table->get(true, hash) == 0);
}
