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
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <iterator>
#include <libbenbot/data-structures/ContinuationHistory.hpp>
#include <libbenbot/data-structures/HistoryTable.hpp>
#include <libbenbot/data-structures/TranspositionTable.hpp>
#include <libbenbot/search/MoveOrderer.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/FEN.hpp>
#include <libchess/notation/UCI.hpp>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

inline constexpr auto TAGS { "[search][MoveOrderer]" };

using ben_bot::search::MoveOrderer;
using Category = MoveOrderer::Category;
using chess::game::Position;
using chess::moves::Move;

namespace {

// white can take the queen (c4b5) or the rook (c4d5) with the c-pawn, which both win
// material, while Bxe4 loses the bishop for a pawn. Nf3 steps onto a square the e4 pawn
// attacks, & there are no promotions or checks
constexpr std::string_view FEN { "4k3/8/8/1q1r1p2/2P1p3/3B4/8/4K1N1 w - - 0 1" };

// the tables are all empty, so the history scores are all 0
struct Tables final {
    ben_bot::TranspositionTable transTable { 1uz };

    ben_bot::HistoryTable history { };

    std::unique_ptr<ben_bot::ContinuationHistory> contHist { std::make_unique<ben_bot::ContinuationHistory>() };

    [[nodiscard]] auto orderer() const -> MoveOrderer
    {
        return { transTable, history, *contHist };
    }
};

[[nodiscard]] auto position() -> Position
{
    return chess::notation::from_fen(FEN).value();
}

[[nodiscard]] auto uci_move(const std::string_view uci) -> Move
{
    return chess::notation::from_uci(position(), uci).value();
}

// the previous moves are null moves, like at the root
[[nodiscard]] auto make_node(const std::optional<Move> ttMove, const std::span<const Move> killers) -> MoveOrderer::Node
{
    return { .ttMove = ttMove, .killers = killers, .prevMove = Move { }, .ownPrevMove = Move { } };
}

[[nodiscard]] auto index_of(const std::span<const Move> moves, const std::string_view uci) -> std::ptrdiff_t
{
    const auto it = std::ranges::find(moves, uci_move(uci));

    REQUIRE(it != moves.end());

    return std::distance(moves.begin(), it);
}

} // namespace

TEST_CASE("MoveOrderer - categories", TAGS)
{
    const auto pos = position();

    const std::array killers { uci_move("g1f3") };

    const auto node = make_node(uci_move("d3c2"), killers);

    REQUIRE(MoveOrderer::categorize(pos, uci_move("d3c2"), node) == Category::TTMove);
    REQUIRE(MoveOrderer::categorize(pos, uci_move("c4b5"), node) == Category::GoodCapture);
    REQUIRE(MoveOrderer::categorize(pos, uci_move("c4d5"), node) == Category::GoodCapture);
    REQUIRE(MoveOrderer::categorize(pos, uci_move("d3e4"), node) == Category::BadCapture);
    REQUIRE(MoveOrderer::categorize(pos, uci_move("g1f3"), node) == Category::Killer);
    REQUIRE(MoveOrderer::categorize(pos, uci_move("g1h3"), node) == Category::Quiet);
    REQUIRE(MoveOrderer::categorize(pos, uci_move("g1f3"), make_node(std::nullopt, { })) == Category::Quiet);
}

TEST_CASE("MoveOrderer - TT move goes first", TAGS)
{
    const auto pos = position();

    const Tables tables;

    // the TT move goes first, even if it's a losing capture
    for (const auto* const ttMove : { "d3e4", "g1h3", "c4d5" }) {
        auto moves = chess::moves::generate(pos);

        tables.orderer().order(pos, moves, make_node(uci_move(ttMove), { }));

        REQUIRE(moves.front() == uci_move(ttMove));
    }
}

TEST_CASE("MoveOrderer - captures, killers & quiets", TAGS)
{
    const auto pos = position();

    const Tables tables;

    const std::array killers { uci_move("g1f3") };

    auto moves = chess::moves::generate(pos);

    tables.orderer().order(pos, moves, make_node(std::nullopt, killers));

    // good captures, most valuable victim first
    REQUIRE(index_of(moves, "c4b5") == 0);
    REQUIRE(index_of(moves, "c4d5") == 1);

    // then the killer, even though it moves onto a square a pawn attacks
    REQUIRE(index_of(moves, "g1f3") == 2);

    // & the losing capture goes last
    REQUIRE(index_of(moves, "d3e4") == std::ssize(moves) - 1);

    for (auto idx = 3uz; idx + 1uz < moves.size(); ++idx)
        REQUIRE(MoveOrderer::categorize(pos, moves[idx], make_node(std::nullopt, killers)) == Category::Quiet);
}

TEST_CASE("MoveOrderer - quiescence captures", TAGS)
{
    const auto pos = position();

    const Tables tables;

    auto moves = chess::moves::generate<true>(pos);

    REQUIRE(moves.size() == 3uz);

    tables.orderer().order_captures(pos, moves);

    // these are ordered by victim only, so the losing capture of the pawn isn't
    // treated differently than it would be if it won material
    REQUIRE(moves[0uz] == uci_move("c4b5"));
    REQUIRE(moves[1uz] == uci_move("c4d5"));
    REQUIRE(moves[2uz] == uci_move("d3e4"));
}
