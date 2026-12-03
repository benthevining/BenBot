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
#include <libbenbot/data-structures/CounterMoves.hpp>
#include <libbenbot/search/Context.hpp>
#include <libbenbot/search/Options.hpp>
#include <libchess/board/BitboardIndex.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/pieces/PieceTypes.hpp>

inline constexpr auto TAGS { "[data-structures][CounterMoves]" };

using ben_bot::CounterMoves;
using chess::board::Square;
using chess::moves::Move;
using PieceType = chess::pieces::Type;

namespace {

using enum chess::board::File;
using enum chess::board::Rank;

const Move whiteNf3 { Square { G, One }, Square { F, Three }, PieceType::Knight };
const Move whiteNc3 { Square { B, One }, Square { C, Three }, PieceType::Knight };
const Move blackE5 { Square { E, Seven }, Square { E, Five }, PieceType::Pawn };
const Move blackNc6 { Square { B, Eight }, Square { C, Six }, PieceType::Knight };

// returns the number of moves (of either color) that have a counter move. The table is
// indexed by piece type & to-square only, so the from-square doesn't matter (it only has
// to differ from the to-square)
[[nodiscard]] auto count_counter_moves(const CounterMoves& table) -> std::size_t
{
    using chess::board::BitboardIndex;

    std::size_t count { 0uz };

    for (const auto type : { PieceType::Pawn, PieceType::Knight, PieceType::Bishop,
             PieceType::Rook, PieceType::Queen, PieceType::King }) {
        for (auto to = 0uz; to < 64uz; ++to) {
            const Move move {
                Square::from_index(static_cast<BitboardIndex>(to == 0uz ? 1uz : 0uz)),
                Square::from_index(static_cast<BitboardIndex>(to)),
                type
            };

            for (const bool isWhite : { true, false }) {
                if (not table.get(isWhite, move).is_null())
                    ++count;
            }
        }
    }

    return count;
}

} // namespace

TEST_CASE("Counter moves - a new table has no counter moves", TAGS)
{
    const CounterMoves table;

    REQUIRE(table.get(true, whiteNf3).is_null());
    REQUIRE(table.get(false, blackE5).is_null());
}

TEST_CASE("Counter moves - storing & getting", TAGS)
{
    CounterMoves table;

    table.store(true, whiteNf3, blackE5);

    REQUIRE(table.get(true, whiteNf3) == blackE5);

    SECTION("Storing again replaces the counter move")
    {
        table.store(true, whiteNf3, blackNc6);

        REQUIRE(table.get(true, whiteNf3) == blackNc6);
    }

    SECTION("The same move by the other color has its own entry")
    {
        REQUIRE(table.get(false, whiteNf3).is_null());
    }

    SECTION("Moves are identified by piece & to-square only")
    {
        // a knight from d2 to f3 is the same entry as Nf3 from g1
        REQUIRE(table.get(true, Move { Square { D, Two }, Square { F, Three }, PieceType::Knight }) == blackE5);

        REQUIRE(table.get(true, whiteNc3).is_null());
    }

    SECTION("Clearing removes the counter moves")
    {
        table.clear();

        REQUIRE(table.get(true, whiteNf3).is_null());
    }
}

TEST_CASE("Counter moves - a null previous move has no counter move", TAGS)
{
    CounterMoves table;

    table.store(true, Move { }, blackE5);

    REQUIRE(table.get(true, Move { }).is_null());
}

TEST_CASE("Search context - clear_history() clears the counter moves", TAGS)
{
    ben_bot::search::Context ctx;

    ctx.set_position(chess::game::Position { });

    ben_bot::search::Options options;
    options.depth = 6uz;

    ctx.set_options(options);

    // the setters above abort any in-progress search, so clear that before searching
    ctx.reset_abort();

    ctx.search();

    REQUIRE(count_counter_moves(ctx.get_counter_moves()) > 0uz);

    ctx.clear_history();

    REQUIRE(count_counter_moves(ctx.get_counter_moves()) == 0uz);
}
