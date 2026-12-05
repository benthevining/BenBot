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
#include <libchess/board/File.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/Descriptive.hpp>
#include <libchess/notation/FEN.hpp>
#include <libchess/notation/UCI.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <libchess/uci/Printing.hpp>
#include <string_view>

inline constexpr auto TAGS { "[game][Chess960]" };

using chess::board::File;
using chess::board::Rank;
using chess::board::Square;
using chess::game::Position;
using chess::moves::Move;
using chess::pieces::Color;

using PieceType = chess::pieces::Type;

using chess::notation::from_alg;
using chess::notation::from_descriptive;
using chess::notation::from_fen;
using chess::notation::from_uci;
using chess::notation::to_alg;
using chess::notation::to_descriptive;
using chess::notation::to_fen;
using chess::notation::to_uci;

namespace {

[[nodiscard]] auto is_legal_move(const Position& position, const Move move) -> bool
{
    return std::ranges::contains(chess::moves::generate(position), move);
}

[[nodiscard]] auto count_castling_moves(const Position& position) -> size_t
{
    return static_cast<size_t>(
        std::ranges::count_if(
            chess::moves::generate(position),
            [](const Move move) { return move.is_castling(); }));
}

// checks the king & rook landed where they should & that the hash was updated correctly
void check_castled(
    const Position& position, const Move move,
    const Square kingTo, const Square rookTo)
{
    REQUIRE(move.is_castling());
    REQUIRE(is_legal_move(position, move));

    const auto after = after_move(position, move);

    const auto& pieces = position.is_white_to_move() ? after.whitePieces : after.blackPieces;

    REQUIRE(pieces.get_king_location() == kingTo);
    REQUIRE(pieces.rooks.test(rookTo));
    REQUIRE(pieces.get_piece_on(kingTo) == PieceType::King);
    REQUIRE(pieces.get_piece_on(rookTo) == PieceType::Rook);

    // the number of pieces doesn't change
    REQUIRE(pieces.occupied.count() == position.our_pieces().occupied.count());
    REQUIRE(pieces.rooks.count() == position.our_pieces().rooks.count());

    const auto rights = position.is_white_to_move() ? after.whiteCastlingRights : after.blackCastlingRights;

    REQUIRE(rights.neither());

    auto fresh { after };
    fresh.refresh_zobrist();

    REQUIRE(after.hash == fresh.hash);
}

} // namespace

TEST_CASE("Chess960 - FEN parsing", TAGS)
{
    SECTION("Shredder-FEN")
    {
        const auto position = from_fen("bqnb1rkr/pp3ppp/3ppn2/2p5/5P2/P2P4/NPP1P1PP/BQ1BNRKR w HFhf - 2 9").value();

        REQUIRE(position.whiteCastlingRights.kingside);
        REQUIRE(position.whiteCastlingRights.queenside);
        REQUIRE(position.whiteCastlingRights.kingsideRookFile == File::H);
        REQUIRE(position.whiteCastlingRights.queensideRookFile == File::F);

        REQUIRE(position.blackCastlingRights.kingside);
        REQUIRE(position.blackCastlingRights.queenside);
        REQUIRE(position.blackCastlingRights.kingsideRookFile == File::H);
        REQUIRE(position.blackCastlingRights.queensideRookFile == File::F);
    }

    SECTION("X-FEN uses the outermost rook")
    {
        const auto position = from_fen("rr2k1rr/8/8/8/8/8/8/1R1K1RR1 w KQkq - 0 1").value();

        REQUIRE(position.whiteCastlingRights.kingsideRookFile == File::G);
        REQUIRE(position.whiteCastlingRights.queensideRookFile == File::B);
        REQUIRE(position.blackCastlingRights.kingsideRookFile == File::H);
        REQUIRE(position.blackCastlingRights.queensideRookFile == File::A);
    }

    SECTION("Only some rights")
    {
        const auto position = from_fen("2r1k3/8/8/8/8/8/8/1R2K1R1 w Gc - 0 1").value();

        REQUIRE(position.whiteCastlingRights.kingside);
        REQUIRE_FALSE(position.whiteCastlingRights.queenside);
        REQUIRE(position.whiteCastlingRights.kingsideRookFile == File::G);

        REQUIRE_FALSE(position.blackCastlingRights.kingside);
        REQUIRE(position.blackCastlingRights.queenside);
        REQUIRE(position.blackCastlingRights.queensideRookFile == File::C);
    }

    SECTION("Standard KQkq")
    {
        const auto position = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1").value();

        REQUIRE(position.whiteCastlingRights.kingsideRookFile == File::H);
        REQUIRE(position.whiteCastlingRights.queensideRookFile == File::A);
        REQUIRE(position.blackCastlingRights.kingsideRookFile == File::H);
        REQUIRE(position.blackCastlingRights.queensideRookFile == File::A);
    }

    SECTION("Standard position written in Shredder-FEN")
    {
        const auto position = from_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w HAha - 0 1").value();

        REQUIRE(position == Position { });
    }
}

TEST_CASE("Chess960 - FEN round trips", TAGS)
{
    SECTION("Standard castling prints KQkq")
    {
        static constexpr std::string_view fen { "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1" };

        REQUIRE(to_fen(from_fen(fen).value()) == fen);

        // Shredder-FEN for a standard-compatible position is printed as KQkq
        REQUIRE(to_fen(from_fen("r3k2r/8/8/8/8/8/8/R3K2R w HAha - 0 1").value()) == fen);
    }

    SECTION("Chess960 castling prints Shredder-FEN")
    {
        for (const std::string_view fen : {
                 "bqnb1rkr/pp3ppp/3ppn2/2p5/5P2/P2P4/NPP1P1PP/BQ1BNRKR w HFhf - 2 9",
                 "b1q1rrkb/pppppppp/3nn3/8/P7/1PPP4/4PPPP/BQNNRKRB w GE - 1 9",
                 "qbbnnrkr/2pp2pp/p7/1p2pp2/8/P3PP2/1PPP1KPP/QBBNNR1R w hf - 0 9",
                 "nnrqk1bb/p1ppp2p/5rp1/1p3p2/1P4P1/5P1P/P1PPP3/NNRQKRBB w FCc - 0 1" }) {
            INFO(fen);
            REQUIRE(to_fen(from_fen(fen).value()) == fen);
        }
    }

    SECTION("X-FEN is printed as Shredder-FEN")
    {
        REQUIRE(to_fen(from_fen("r1k1r2q/p1ppp1pp/8/8/8/8/P1PPP1PP/R1K1R2Q w KQkq - 0 1").value())
                == "r1k1r2q/p1ppp1pp/8/8/8/8/P1PPP1PP/R1K1R2Q w EAea - 0 1");
    }

    SECTION("Mixed standard & Chess960 rights")
    {
        // White's rights are standard, but Black's aren't, so everything is printed Shredder-style
        REQUIRE(to_fen(from_fen("1r2k1r1/8/8/8/8/8/8/R3K2R w KQgb - 0 1").value())
                == "1r2k1r1/8/8/8/8/8/8/R3K2R w HAgb - 0 1");
    }
}

TEST_CASE("Chess960 - Move encoding", TAGS)
{
    SECTION("Standard castling is unchanged")
    {
        static constexpr auto move = chess::moves::castling(
            Square { File::E, Rank::One }, Square { File::H, Rank::One });

        STATIC_REQUIRE(move == chess::moves::castle_kingside(Color::White));
        STATIC_REQUIRE(move.is_castling());
        STATIC_REQUIRE(not move.is_chess960_castling());
        STATIC_REQUIRE(move.is_kingside_castling());
        STATIC_REQUIRE(move.piece() == PieceType::King);
        STATIC_REQUIRE(not move.is_promotion());
        STATIC_REQUIRE(not move.promoted_type().has_value());

        static constexpr auto queenside = chess::moves::castling(
            Square { File::E, Rank::Eight }, Square { File::A, Rank::Eight });

        STATIC_REQUIRE(queenside == chess::moves::castle_queenside(Color::Black));
        STATIC_REQUIRE(not queenside.is_kingside_castling());
    }

    SECTION("Chess960 castling")
    {
        static constexpr auto move = chess::moves::castling(
            Square { File::F, Rank::One }, Square { File::G, Rank::One });

        STATIC_REQUIRE(move.is_castling());
        STATIC_REQUIRE(move.is_chess960_castling());
        STATIC_REQUIRE(move.is_kingside_castling());
        STATIC_REQUIRE(move.piece() == PieceType::King);
        STATIC_REQUIRE(not move.is_promotion());
        STATIC_REQUIRE(not move.is_under_promotion());
        STATIC_REQUIRE(not move.promoted_type().has_value());

        // not the same as the regular king move to the same square
        STATIC_REQUIRE(move != Move { Square { File::F, Rank::One }, Square { File::G, Rank::One }, PieceType::King });

        static constexpr auto squares = move.castling_squares();

        STATIC_REQUIRE(squares.kingFrom == Square { File::F, Rank::One });
        STATIC_REQUIRE(squares.kingTo == Square { File::G, Rank::One });
        STATIC_REQUIRE(squares.rookFrom == Square { File::G, Rank::One });
        STATIC_REQUIRE(squares.rookTo == Square { File::F, Rank::One });
    }

    SECTION("Chess960 queenside castling")
    {
        static constexpr auto move = chess::moves::castling(
            Square { File::B, Rank::Eight }, Square { File::A, Rank::Eight });

        STATIC_REQUIRE(move.is_castling());
        STATIC_REQUIRE(not move.is_kingside_castling());

        static constexpr auto squares = move.castling_squares();

        STATIC_REQUIRE(squares.kingTo == Square { File::C, Rank::Eight });
        STATIC_REQUIRE(squares.rookTo == Square { File::D, Rank::Eight });
    }

    SECTION("Regular king moves aren't castling")
    {
        static constexpr Move move { Square { File::F, Rank::One }, Square { File::G, Rank::One }, PieceType::King };

        STATIC_REQUIRE(not move.is_castling());
        STATIC_REQUIRE(not move.is_chess960_castling());
    }
}

TEST_CASE("Chess960 - castling edge cases", TAGS)
{
    SECTION("King already on its destination")
    {
        const auto position = from_fen("6k1/8/8/8/8/8/8/R5KR w HA - 0 1").value();

        check_castled(position,
            chess::moves::castling(Square { File::G, Rank::One }, Square { File::H, Rank::One }),
            Square { File::G, Rank::One }, Square { File::F, Rank::One });

        check_castled(position,
            chess::moves::castling(Square { File::G, Rank::One }, Square { File::A, Rank::One }),
            Square { File::C, Rank::One }, Square { File::D, Rank::One });
    }

    SECTION("Rook already on its destination")
    {
        const auto position = from_fen("3k4/8/8/8/8/8/6PP/1R1K1R2 w KQ - 0 1").value();

        check_castled(position,
            chess::moves::castling(Square { File::D, Rank::One }, Square { File::F, Rank::One }),
            Square { File::G, Rank::One }, Square { File::F, Rank::One });
    }

    SECTION("King & rook swap squares")
    {
        const auto position = from_fen("6k1/6p1/8/8/8/8/8/5KR1 w G - 0 1").value();

        check_castled(position,
            chess::moves::castling(Square { File::F, Rank::One }, Square { File::G, Rank::One }),
            Square { File::G, Rank::One }, Square { File::F, Rank::One });

        // the regular king move to G1 is impossible, since our rook is there
        REQUIRE(count_castling_moves(position) == 1uz);
    }

    SECTION("King & rook swap squares (queenside)")
    {
        const auto position = from_fen("1r1k4/8/8/8/8/8/8/6K1 b b - 0 1").value();

        // the king lands on C8 & the rook on D8, the king's starting square
        check_castled(position,
            chess::moves::castling(Square { File::D, Rank::Eight }, Square { File::B, Rank::Eight }),
            Square { File::C, Rank::Eight }, Square { File::D, Rank::Eight });
    }

    SECTION("King lands on the rook's square")
    {
        const auto position = from_fen("8/8/8/4B2b/6nN/8/5P2/2R1K2k w Q - 0 1").value();

        check_castled(position,
            chess::moves::castling(Square { File::E, Rank::One }, Square { File::C, Rank::One }),
            Square { File::C, Rank::One }, Square { File::D, Rank::One });
    }

    SECTION("Rook's path must be empty")
    {
        // the king is already on C1, but the rook on A1 can't get to D1 past the knight
        const auto position = from_fen("6k1/8/8/8/8/8/8/RNK5 w A - 0 1").value();

        REQUIRE(count_castling_moves(position) == 0uz);
    }

    SECTION("King's path must be empty")
    {
        const auto position = from_fen("6k1/8/8/8/8/8/8/1K2N2R w H - 0 1").value();

        REQUIRE(count_castling_moves(position) == 0uz);
    }

    SECTION("King can't pass through an attacked square")
    {
        // the king would pass through E1, which the rook on E8 attacks
        const auto position = from_fen("4r1k1/8/8/8/8/8/8/1K5R w H - 0 1").value();

        REQUIRE(count_castling_moves(position) == 0uz);
    }

    SECTION("King can't land on an attacked square")
    {
        const auto position = from_fen("6r1/k7/8/8/8/8/8/5K1R w H - 0 1").value();

        REQUIRE(count_castling_moves(position) == 0uz);
    }

    SECTION("Castling rook shielding the king's destination")
    {
        // the rook on B1 blocks the queen's attack on C1 until it moves
        const auto position = from_fen("6k1/8/8/8/8/8/8/qR2K3 w B - 0 1").value();

        REQUIRE(count_castling_moves(position) == 0uz);
    }

    SECTION("Can't castle out of check")
    {
        const auto position = from_fen("5rk1/8/8/8/8/8/8/1R3K1R w HB - 0 1").value();

        REQUIRE(count_castling_moves(position) == 0uz);
    }

    SECTION("Rights are lost when the castling rook moves")
    {
        auto position = from_fen("7k/8/8/8/8/8/8/1R2K1R1 w GB - 0 1").value();

        position.make_move(from_uci(position, "g1g2").value());

        REQUIRE_FALSE(position.whiteCastlingRights.kingside);
        REQUIRE(position.whiteCastlingRights.queenside);
    }

    SECTION("Rights aren't lost when another rook moves off the back rank")
    {
        // the A1 rook isn't a castling rook (the B1 rook is), & the G4 rook is on the castling
        // rook's file, but not on the back rank
        auto position = from_fen("7k/8/8/8/6R1/8/8/RR2K1R1 w GB - 0 1").value();

        position.make_move(from_uci(position, "a1a2").value());
        position.make_null_move();
        position.make_move(from_uci(position, "g4g5").value());

        REQUIRE(position.whiteCastlingRights.kingside);
        REQUIRE(position.whiteCastlingRights.queenside);
    }

    SECTION("Rights are lost when the castling rook is captured")
    {
        auto position = from_fen("1r4k1/8/8/8/8/8/8/1RK3R1 b GB - 0 1").value();

        position.make_move(from_uci(position, "b8b1").value());

        REQUIRE_FALSE(position.whiteCastlingRights.queenside);
        REQUIRE(position.whiteCastlingRights.kingside);
    }
}

TEST_CASE("Chess960 - UCI notation", TAGS)
{
    // the king is already on G1, so kingside castling only moves the rook
    const auto pos = from_fen("6k1/8/8/8/8/8/8/R5KR w HA - 0 1").value();

    const auto kingside = chess::moves::castling(Square { File::G, Rank::One }, Square { File::H, Rank::One });

    SECTION("Printing")
    {
        REQUIRE(to_uci(kingside) == "g1g1");
        REQUIRE(to_uci(kingside, true) == "g1h1");

        const auto queenside = chess::moves::castling(Square { File::G, Rank::One }, Square { File::A, Rank::One });

        REQUIRE(to_uci(queenside) == "g1c1");
        REQUIRE(to_uci(queenside, true) == "g1a1");
    }

    SECTION("Standard castling printed in Chess960 form")
    {
        REQUIRE(to_uci(chess::moves::castle_kingside(Color::White), true) == "e1h1");
        REQUIRE(to_uci(chess::moves::castle_queenside(Color::White), true) == "e1a1");
        REQUIRE(to_uci(chess::moves::castle_kingside(Color::Black), true) == "e8h8");
        REQUIRE(to_uci(chess::moves::castle_queenside(Color::Black), true) == "e8a8");

        // non-castling moves aren't affected
        REQUIRE(to_uci(from_uci(Position { }, "g1f3").value(), true) == "g1f3");
    }

    SECTION("Parsing king-takes-rook")
    {
        REQUIRE(from_uci(pos, "g1h1").value() == kingside);

        const auto standard = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1").value();

        REQUIRE(from_uci(standard, "e1h1").value() == chess::moves::castle_kingside(Color::White));
        REQUIRE(from_uci(standard, "e1a1").value() == chess::moves::castle_queenside(Color::White));
    }

    SECTION("Parsing the king's move")
    {
        const auto queenside = from_uci(pos, "g1c1").value();

        REQUIRE(queenside.is_castling());
        REQUIRE(queenside.castling_squares().rookFrom == Square { File::A, Rank::One });

        // with the king already on its destination square, this is how it's written without
        // Chess960 mode
        REQUIRE(from_uci(pos, "g1g1").value() == kingside);

        // a regular king move is still a regular king move
        REQUIRE_FALSE(from_uci(pos, "g1f1").value().is_castling());
    }

    SECTION("Round trips of all legal moves")
    {
        for (const std::string_view fen : {
                 "bqnb1rkr/pp3ppp/3ppn2/2p5/5P2/P2P4/NPP1P1PP/BQ1BNRKR w HFhf - 2 9",
                 "4r3/3k4/8/8/8/8/6PP/qR1K1R2 w KQ - 0 1",
                 "8/8/8/4B2b/6nN/8/5P2/2R1K2k w Q - 0 1",
                 "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1",
                 "6k1/6p1/8/8/8/8/8/5KR1 w G - 0 1" }) {
            INFO(fen);

            const auto start = from_fen(fen).value();

            for (const auto move : chess::moves::generate(start)) {
                INFO(to_uci(move, true));
                REQUIRE(from_uci(start, to_uci(move, true)).value() == move);
            }
        }
    }

    SECTION("Printing mode")
    {
        REQUIRE_FALSE(chess::uci::printing::is_chess960());

        chess::uci::printing::set_chess960(true);
        REQUIRE(chess::uci::printing::is_chess960());

        chess::uci::printing::set_chess960(false);
        REQUIRE_FALSE(chess::uci::printing::is_chess960());
    }
}

TEST_CASE("Chess960 - algebraic & descriptive notation", TAGS)
{
    // the king is on B1, so kingside castling's "to" square (the rook on C1) is on the queenside
    const auto kingsidePos  = from_fen("6kr/8/8/8/8/8/8/1KR5 w C - 0 1").value();
    const auto queensidePos = from_fen("6kr/8/8/8/8/8/8/RK6 w A - 0 1").value();

    const auto kingside  = chess::moves::castling(Square { File::B, Rank::One }, Square { File::C, Rank::One });
    const auto queenside = chess::moves::castling(Square { File::B, Rank::One }, Square { File::A, Rank::One });

    REQUIRE(is_legal_move(kingsidePos, kingside));
    REQUIRE(is_legal_move(queensidePos, queenside));

    SECTION("Algebraic")
    {
        REQUIRE(to_alg(kingsidePos, kingside) == "O-O");
        REQUIRE(to_alg(queensidePos, queenside) == "O-O-O");

        REQUIRE(from_alg(kingsidePos, "O-O").value() == kingside);
        REQUIRE(from_alg(queensidePos, "O-O-O").value() == queenside);
    }

    SECTION("Descriptive")
    {
        REQUIRE(to_descriptive(kingsidePos, kingside) == "O-O");
        REQUIRE(to_descriptive(queensidePos, queenside) == "O-O-O");

        REQUIRE(from_descriptive(kingsidePos, "O-O").value() == kingside);
        REQUIRE(from_descriptive(queensidePos, "0-0-0").value() == queenside);
    }
}
