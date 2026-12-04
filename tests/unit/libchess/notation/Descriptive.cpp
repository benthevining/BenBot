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

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <initializer_list>
#include <libchess/board/File.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/Descriptive.hpp>
#include <libchess/notation/FEN.hpp>
#include <libchess/notation/MoveFormats.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <set>
#include <string>
#include <string_view>
#include <utility>

inline constexpr auto TAGS { "[notation][Descriptive]" };

using chess::board::File;
using chess::board::Rank;
using chess::board::Square;
using chess::game::Position;
using chess::moves::Move;
using PieceType = chess::pieces::Type;

using chess::notation::from_alg;
using chess::notation::from_descriptive;
using chess::notation::from_fen;
using chess::notation::to_alg;
using chess::notation::to_descriptive;

namespace {

// Parses each descriptive move, checks that it's the same move as the algebraic move it's
// paired with & that it prints back the same, then makes the move
void play_moves(
    Position&                                                            position,
    std::initializer_list<std::pair<std::string_view, std::string_view>> moves)
{
    for (const auto& [descriptive, algebraic] : moves) {
        INFO(descriptive);

        const auto move = from_descriptive(position, descriptive);

        REQUIRE(move.has_value());

        REQUIRE(*move == from_alg(position, algebraic).value());

        REQUIRE(to_descriptive(position, *move) == descriptive);

        position.make_move(*move);
    }
}

// Checks that the given algebraic move prints as the given descriptive string, & that the
// descriptive string parses back to the same move
void check_move(
    const Position& position, const std::string_view algebraic, const std::string_view descriptive)
{
    INFO(algebraic);

    const auto move = from_alg(position, algebraic).value();

    REQUIRE(to_descriptive(position, move) == descriptive);

    const auto parsed = from_descriptive(position, descriptive);

    REQUIRE(parsed.has_value());

    REQUIRE(*parsed == move);
}

} // namespace

TEST_CASE("Descriptive notation - openings", TAGS)
{
    SECTION("Ruy Lopez, Exchange Variation")
    {
        Position position { };

        play_moves(position,
            { { "P-K4", "e4" },
                { "P-K4", "e5" },
                { "N-KB3", "Nf3" },
                { "N-QB3", "Nc6" },
                { "B-QN5", "Bb5" },
                { "P-QR3", "a6" },
                { "BxN", "Bxc6" },
                { "QPxB", "dxc6" },
                { "O-O", "O-O" },
                { "P-KB3", "f6" },
                { "P-Q4", "d4" },
                { "PxP", "exd4" },
                { "NxP", "Nxd4" },
                { "P-QB4", "c5" },
                { "N-QN3", "Nb3" },
                { "QxQ", "Qxd1" },
                { "RxQ", "Rxd1" },
                { "B-KN5", "Bg4" } });
    }

    SECTION("Sicilian Defense")
    {
        Position position { };

        play_moves(position,
            { { "P-K4", "e4" },
                { "P-QB4", "c5" },
                { "N-KB3", "Nf3" },
                { "P-Q3", "d6" },
                { "P-Q4", "d4" },
                { "PxP", "cxd4" },
                { "NxP", "Nxd4" },
                { "N-KB3", "Nf6" },
                { "N-QB3", "Nc3" },
                { "P-QR3", "a6" } });
    }

    SECTION("Black's ranks are counted from Black's side")
    {
        auto position = from_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1").value();

        {
            const auto move = from_descriptive(position, "N-KB3").value();

            REQUIRE(move.piece() == PieceType::Knight);
            REQUIRE(move.from() == Square { File::G, Rank::Eight });
            REQUIRE(move.to() == Square { File::F, Rank::Six });
        }

        {
            const auto move = from_descriptive(position, "P-Q4").value();

            REQUIRE(move.piece() == PieceType::Pawn);
            REQUIRE(move.from() == Square { File::D, Rank::Seven });
            REQUIRE(move.to() == Square { File::D, Rank::Five });
        }

        check_move(position, "a6", "P-QR3");
        check_move(position, "h5", "P-KR4");
        check_move(position, "Nc6", "N-QB3");
    }
}

TEST_CASE("Descriptive notation - captures", TAGS)
{
    SECTION("Piece captures")
    {
        const auto position = from_fen("4k3/8/2q5/8/4b3/8/3N4/4K3 w - - 0 1").value();

        check_move(position, "Nxe4", "NxB");
    }

    SECTION("Pawn captures")
    {
        const auto position = from_fen("4k3/8/8/3n4/4P3/8/8/4K3 w - - 0 1").value();

        check_move(position, "exd5", "PxN");
    }

    SECTION("Black pawn captures")
    {
        const auto position = from_fen("4k3/8/8/3p4/4R3/8/8/4K3 b - - 0 1").value();

        check_move(position, "dxe4", "PxR");
    }

    SECTION("En passant")
    {
        SECTION("White")
        {
            auto position = from_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1").value();

            const auto move = from_descriptive(position, "PxP").value();

            REQUIRE(move.from() == Square { File::E, Rank::Five });
            REQUIRE(move.to() == Square { File::D, Rank::Six });

            REQUIRE(to_descriptive(position, move) == "PxP");

            REQUIRE(from_descriptive(position, "PxP e.p.").value() == move);
            REQUIRE(from_descriptive(position, "PxPep").value() == move);

            position.make_move(move);

            REQUIRE(position.blackPieces.pawns.none());
        }

        SECTION("Black")
        {
            auto position = from_fen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1").value();

            const auto move = from_descriptive(position, "PxP").value();

            REQUIRE(move.from() == Square { File::D, Rank::Four });
            REQUIRE(move.to() == Square { File::E, Rank::Three });

            REQUIRE(to_descriptive(position, move) == "PxP");

            position.make_move(move);

            REQUIRE(position.whitePieces.pawns.none());
        }

        SECTION("Two pawns can take en passant")
        {
            const auto position = from_fen("4k3/8/8/2PpP3/8/8/8/4K3 w - d6 0 1").value();

            check_move(position, "cxd6", "QBPxP");
            check_move(position, "exd6", "KPxP");
        }
    }
}

TEST_CASE("Descriptive notation - disambiguation", TAGS)
{
    SECTION("Rooks on different sides of the board")
    {
        const auto position = from_fen("4k3/8/8/8/8/8/4K3/R6R w - - 0 1").value();

        check_move(position, "Rad1", "QR-Q1");
        check_move(position, "Rhd1", "KR-Q1");

        // only one rook can reach these squares
        check_move(position, "Ra2", "R-QR2");
        check_move(position, "Rh8+", "R-KR8ch");
    }

    SECTION("Rooks on the same side of the board")
    {
        const auto position = from_fen("4k3/8/8/8/8/8/8/R1R1K3 w - - 0 1").value();

        check_move(position, "Rab1", "R(QR1)-QN1");
        check_move(position, "Rcb1", "R(QB1)-QN1");
        check_move(position, "Rd1", "R-Q1");
    }

    SECTION("Rooks on the same file")
    {
        // both rooks are on the queenside, so the square they move from is needed
        const auto position = from_fen("4k3/8/8/8/R7/8/8/R3K3 w - - 0 1").value();

        check_move(position, "R1a2", "R(QR1)-QR2");
        check_move(position, "R4a2", "R(QR4)-QR2");
    }

    SECTION("Knight captures")
    {
        const auto position = from_fen("4k3/8/8/6N1/4p3/2N5/8/4K3 w - - 0 1").value();

        check_move(position, "Ncxe4", "QNxP");
        check_move(position, "Ngxe4", "KNxP");
    }

    SECTION("Captures of the same piece type on different squares")
    {
        const auto position = from_fen("4k3/8/8/2p1p3/3P4/8/8/4K3 w - - 0 1").value();

        check_move(position, "dxc5", "PxP(QB5)");
        check_move(position, "dxe5", "PxP(K5)");
    }

    SECTION("Pawn captures with qualifier")
    {
        const auto position = from_fen("4k3/8/8/3p4/2P1P3/8/8/4K3 w - - 0 1").value();

        check_move(position, "cxd5", "QBPxP");
        check_move(position, "exd5", "KPxP");
    }

    SECTION("Pawn captures with qualifier & target square")
    {
        const auto position = from_fen("4k3/8/8/1p1p1p2/2P1P3/8/8/4K3 w - - 0 1").value();

        check_move(position, "cxd5", "QBPxP(Q5)");
        check_move(position, "exd5", "KPxP(Q5)");
        check_move(position, "cxb5", "PxP(QN5)");
        check_move(position, "exf5", "PxP(KB5)");
    }

    SECTION("Black pawn captures with qualifier")
    {
        const auto position = from_fen("4k3/8/8/2p1p3/3P4/8/8/4K3 b - - 0 1").value();

        check_move(position, "cxd4", "QBPxP");
        check_move(position, "exd4", "KPxP");
    }

    SECTION("Queens are qualified by their starting square")
    {
        const auto position = from_fen("7k/8/8/3p4/8/8/Q5Q1/4K3 w - - 0 1").value();

        check_move(position, "Qaxd5", "Q(QR2)xP(Q5)");
        check_move(position, "Qgxd5", "Q(KN2)xP(Q5)");
    }

    SECTION("Not needed")
    {
        const auto position = from_fen("4k3/8/8/8/8/5N2/8/1N2K3 w - - 0 1").value();

        check_move(position, "Nc3", "N-QB3");
        check_move(position, "Nd4", "N-Q4");
    }
}

TEST_CASE("Descriptive notation - castling", TAGS)
{
    SECTION("White")
    {
        const auto position = from_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1").value();

        check_move(position, "O-O", "O-O");
        check_move(position, "O-O-O", "O-O-O");

        REQUIRE(from_descriptive(position, "0-0").value() == chess::moves::castle_kingside(chess::pieces::Color::White));
        REQUIRE(from_descriptive(position, "0-0-0").value() == chess::moves::castle_queenside(chess::pieces::Color::White));
    }

    SECTION("Black")
    {
        const auto position = from_fen("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1").value();

        check_move(position, "O-O", "O-O");
        check_move(position, "O-O-O", "O-O-O");
    }

    SECTION("With check")
    {
        const auto position = from_fen("5k2/8/8/8/8/8/8/4K2R w K - 0 1").value();

        check_move(position, "O-O+", "O-Och");
    }
}

TEST_CASE("Descriptive notation - promotion", TAGS)
{
    SECTION("Push")
    {
        const auto position = from_fen("4k3/1P6/8/8/8/8/8/4K3 w - - 0 1").value();

        check_move(position, "b8=Q+", "P-QN8=Qch");
        check_move(position, "b8=R+", "P-QN8=Rch");
        check_move(position, "b8=B", "P-QN8=B");
        check_move(position, "b8=N", "P-QN8=N");

        REQUIRE(from_descriptive(position, "P-QN8(Q)").value() == from_alg(position, "b8=Q").value());
        REQUIRE(from_descriptive(position, "P-N8(N)").value() == from_alg(position, "b8=N").value());

        // the promoted type must be given
        REQUIRE(not from_descriptive(position, "P-QN8").has_value());
    }

    SECTION("Black")
    {
        const auto position = from_fen("4k3/8/8/8/8/8/6p1/K7 b - - 0 1").value();

        check_move(position, "g1=Q+", "P-KN8=Qch");
        check_move(position, "g1=N", "P-KN8=N");
    }

    SECTION("Capture")
    {
        const auto position = from_fen("r3k3/1P6/8/8/8/8/8/4K3 w - - 0 1").value();

        check_move(position, "bxa8=Q+", "PxR=Qch");
        check_move(position, "bxa8=N", "PxR=N");
        check_move(position, "b8=Q+", "P-QN8=Qch");

        REQUIRE(from_descriptive(position, "PxR(Q)").value() == from_alg(position, "bxa8=Q").value());
    }
}

TEST_CASE("Descriptive notation - check & checkmate", TAGS)
{
    SECTION("Check")
    {
        const auto position = from_fen("4k3/8/8/8/8/8/8/R5K1 w - - 0 1").value();

        check_move(position, "Ra8+", "R-QR8ch");

        REQUIRE(from_descriptive(position, "R-QR8+").value() == from_alg(position, "Ra8").value());
        REQUIRE(from_descriptive(position, "R-QR8").value() == from_alg(position, "Ra8").value());
    }

    SECTION("Checkmate")
    {
        const auto position = from_fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1").value();

        check_move(position, "Ra8#", "R-QR8#");

        REQUIRE(from_descriptive(position, "R-QR8 mate").value() == from_alg(position, "Ra8").value());
    }

    SECTION("Black")
    {
        const auto position = from_fen("r5k1/8/8/8/8/8/5PPP/6K1 b - - 0 1").value();

        // Black's QR7 is White's QR2
        check_move(position, "Ra2", "R-QR7");
    }

    SECTION("Black checkmate")
    {
        const auto position = from_fen("r5k1/8/8/8/8/8/5PPP/6K1 b - - 0 1").value();

        check_move(position, "Ra1#", "R-QR8#");
    }
}

TEST_CASE("Descriptive notation - parsing", TAGS)
{
    const Position position { };

    SECTION("Case insensitive")
    {
        REQUIRE(from_descriptive(position, "p-k4").value() == from_alg(position, "e4").value());
        REQUIRE(from_descriptive(position, "n-kb3").value() == from_alg(position, "Nf3").value());
    }

    SECTION("Abbreviated file names")
    {
        REQUIRE(from_descriptive(position, "KN-B3").value() == from_alg(position, "Nf3").value());
        REQUIRE(from_descriptive(position, "QRP-R4").value() == from_alg(position, "a4").value());

        // either knight could go to "B3"
        REQUIRE(not from_descriptive(position, "N-B3").has_value());

        // either rook pawn could go to "R4"
        REQUIRE(not from_descriptive(position, "RP-R4").has_value());
        REQUIRE(not from_descriptive(position, "P-R4").has_value());
    }

    SECTION("Captured piece qualifier")
    {
        const auto pos = from_fen("4k3/8/8/2p1p3/3P4/8/8/4K3 w - - 0 1").value();

        REQUIRE(from_descriptive(pos, "PxQBP").value() == from_alg(pos, "dxc5").value());
        REQUIRE(from_descriptive(pos, "PxKP").value() == from_alg(pos, "dxe5").value());
        REQUIRE(not from_descriptive(pos, "PxP").has_value());
    }

    SECTION("Invalid strings")
    {
        REQUIRE(not from_descriptive(position, "").has_value());
        REQUIRE(not from_descriptive(position, "   ").has_value());
        REQUIRE(not from_descriptive(position, "PK4").has_value());
        REQUIRE(not from_descriptive(position, "Z-K4").has_value());
        REQUIRE(not from_descriptive(position, "P-K9").has_value());
        REQUIRE(not from_descriptive(position, "P-Z4").has_value());
        REQUIRE(not from_descriptive(position, "P-KQ4").has_value());
        REQUIRE(not from_descriptive(position, "KQ-Q2").has_value());
        REQUIRE(not from_descriptive(position, "P-K4=").has_value());
        REQUIRE(not from_descriptive(position, "N(KZ1)-KB3").has_value());

        // illegal moves
        REQUIRE(not from_descriptive(position, "N-K4").has_value());
        REQUIRE(not from_descriptive(position, "P-K5").has_value());
        REQUIRE(not from_descriptive(position, "PxP").has_value());

        // a capture written as a quiet move
        const auto pos = from_fen("4k3/8/8/3n4/4P3/8/8/4K3 w - - 0 1").value();

        REQUIRE(not from_descriptive(pos, "P-Q5").has_value());
        REQUIRE(not from_descriptive(pos, "PxB").has_value());
    }
}

TEST_CASE("Descriptive notation - UTF8 piece types", TAGS)
{
    SECTION("White")
    {
        const Position position { };

        REQUIRE(to_descriptive(position, from_alg(position, "Nf3").value(), true) == "\xE2\x99\x98-KB3");
        REQUIRE(to_descriptive(position, from_alg(position, "e4").value(), true) == "\xE2\x99\x99-K4");
    }

    SECTION("Black")
    {
        const auto position = from_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1").value();

        REQUIRE(to_descriptive(position, from_alg(position, "Nf6").value(), true) == "\xE2\x99\x9E-KB3");
    }

    SECTION("Captures use the captured piece's color")
    {
        const auto position = from_fen("4k3/8/8/3n4/4P3/8/8/4K3 w - - 0 1").value();

        REQUIRE(to_descriptive(position, from_alg(position, "exd5").value(), true) == "\xE2\x99\x99x\xE2\x99\x9E");
    }

    SECTION("Qualifiers & promotions")
    {
        const auto position = from_fen("4k3/1P6/8/8/8/8/4K3/R6R w - - 0 1").value();

        REQUIRE(to_descriptive(position, from_alg(position, "Rhd1").value(), true) == "K\xE2\x99\x96-Q1");
        REQUIRE(to_descriptive(position, from_alg(position, "b8=N").value(), true) == "\xE2\x99\x99-QN8=\xE2\x99\x98");
    }

    SECTION("Algebraic promotions")
    {
        const auto position = from_fen("4k3/1P6/8/8/8/8/8/4K3 w - - 0 1").value();

        REQUIRE(to_alg(position, from_alg(position, "b8=N").value(), true) == "b8=\xE2\x99\x98");
    }
}

TEST_CASE("Descriptive notation - move formats", TAGS)
{
    using chess::notation::MoveFormat;

    const Position position { };

    const auto move = from_alg(position, "Nf3").value();

    REQUIRE(chess::notation::format_move(MoveFormat::Descriptive, position, move) == "N-KB3");
    REQUIRE(chess::notation::format_move(MoveFormat::Descriptive, position, move, true) == "\xE2\x99\x98-KB3");
    REQUIRE(chess::notation::parse_move(MoveFormat::Descriptive, position, "N-KB3").value() == move);
}

TEST_CASE("Descriptive notation - round trip of all legal moves", TAGS)
{
    static constexpr std::array fens {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R b KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        "R6R/3Q4/1Q4Q1/4Q3/2Q4Q/Q4Q2/pp1Q4/kBNN1KB1 w - - 0 1",
        "7k/1P3P1p/8/2pPp3/1p1p1p2/8/1P1P1P2/R3K2R w KQ c6 0 1"
    };

    // checks every legal move in the position, & returns the legal moves
    auto check_position = [](const Position& position) {
        const auto moves = chess::moves::generate(position);

        std::set<std::string> strings;

        for (const auto move : moves) {
            const auto text = to_descriptive(position, move);

            INFO(text);

            // each move gets a unique string
            REQUIRE(strings.insert(text).second);

            const auto parsed = from_descriptive(position, text);

            REQUIRE(parsed.has_value());

            REQUIRE(*parsed == move);
        }

        return moves;
    };

    for (const auto* fen : fens) {
        INFO(fen);

        const auto position = from_fen(fen).value();

        for (const auto move : check_position(position)) {
            [[maybe_unused]] const auto replies = check_position(after_move(position, move));
        }
    }
}
