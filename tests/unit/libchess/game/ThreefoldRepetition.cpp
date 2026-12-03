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
#include <libchess/game/Position.hpp>
#include <libchess/game/ThreefoldChecker.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/FEN.hpp>

inline constexpr auto TAGS { "[game][Position][threefold]" };

using chess::notation::from_alg;

TEST_CASE("Position - threefold repetitions", TAGS)
{
    chess::game::Position pos { };

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nc3").value());
    pos.make_move(from_alg(pos, "Nc6").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nb1").value());
    pos.make_move(from_alg(pos, "Nb8").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nc3").value());
    pos.make_move(from_alg(pos, "Nc6").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nb1").value());
    pos.make_move(from_alg(pos, "Nb8").value());

    REQUIRE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nc3").value());

    REQUIRE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nc6").value());

    REQUIRE(pos.is_threefold_repetition());
}

TEST_CASE("Threefold repetition whose first occurrence was more than 50 plies ago", TAGS)
{
    // the fifty-move rule allows up to 100 plies without a capture or pawn move, so a
    // repetition can span that many plies
    chess::game::ThreefoldChecker checker;

    static constexpr auto REPEATED { 1000uz };

    checker.reset(REPEATED);

    for (auto hash = 1uz; hash <= 90uz; ++hash)
        checker.push(hash);

    checker.push(REPEATED);

    REQUIRE_FALSE(checker.is_threefold());
    REQUIRE(checker.repetition_count() == 2uz);

    checker.push(91uz);
    checker.push(92uz);
    checker.push(93uz);
    checker.push(REPEATED);

    REQUIRE(checker.is_threefold());
    REQUIRE(checker.repetition_count() == 3uz);
}

TEST_CASE("Threefold repetition from differing moves", TAGS)
{
    chess::game::Position pos { };

    pos.make_move(from_alg(pos, "Nf3").value());
    pos.make_move(from_alg(pos, "Nf6").value());
    pos.make_move(from_alg(pos, "Ng1").value());
    pos.make_move(from_alg(pos, "Ng8").value());
    pos.make_move(from_alg(pos, "Nc3").value());
    pos.make_move(from_alg(pos, "Nc6").value());
    pos.make_move(from_alg(pos, "Nb1").value());
    pos.make_move(from_alg(pos, "Nb8").value());

    REQUIRE(pos.is_threefold_repetition());
}

TEST_CASE("Position - threefold reps - not threefold if EP possible in starting position", TAGS)
{
    auto pos = chess::notation::from_fen(
        "rnbqkbnr/ppp1pppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 1")
                   .value();

    pos.make_move(from_alg(pos, "Be2").value());
    pos.make_move(from_alg(pos, "Bd7").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Bf1").value());
    pos.make_move(from_alg(pos, "Bc8").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Be2").value());
    pos.make_move(from_alg(pos, "Bd7").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Bf1").value());
    pos.make_move(from_alg(pos, "Bc8").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Be2").value());

    REQUIRE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Bd7").value());

    REQUIRE(pos.is_threefold_repetition());
}

TEST_CASE("Position - threefold reps - an EP square no pawn can capture onto is ignored", TAGS)
{
    // after 1. e4 the EP square is e3, but no black pawn can capture onto it, so the position
    // after 1. e4 is the same one that's reached again after each knight shuffle
    chess::game::Position pos { };

    pos.make_move(from_alg(pos, "e4").value());

    REQUIRE(pos.enPassantTargetSquare.has_value());

    pos.make_move(from_alg(pos, "Nc6").value());
    pos.make_move(from_alg(pos, "Nf3").value());
    pos.make_move(from_alg(pos, "Nb8").value());
    pos.make_move(from_alg(pos, "Ng1").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nc6").value());
    pos.make_move(from_alg(pos, "Nf3").value());
    pos.make_move(from_alg(pos, "Nb8").value());
    pos.make_move(from_alg(pos, "Ng1").value());

    REQUIRE(pos.is_threefold_repetition());
}

TEST_CASE("Position - threefold reps - unusable EP square in the starting FEN is ignored", TAGS)
{
    auto pos = chess::notation::from_fen(
        "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1")
                   .value();

    pos.make_move(from_alg(pos, "Nc6").value());
    pos.make_move(from_alg(pos, "Nf3").value());
    pos.make_move(from_alg(pos, "Nb8").value());
    pos.make_move(from_alg(pos, "Ng1").value());

    REQUIRE_FALSE(pos.is_threefold_repetition());

    pos.make_move(from_alg(pos, "Nc6").value());
    pos.make_move(from_alg(pos, "Nf3").value());
    pos.make_move(from_alg(pos, "Nb8").value());
    pos.make_move(from_alg(pos, "Ng1").value());

    REQUIRE(pos.is_threefold_repetition());

    // the FEN still has the EP square, since it's part of the standard notation
    REQUIRE(chess::notation::to_fen(chess::notation::from_fen(
                "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1")
                    .value())
            == "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
}

TEST_CASE("Position - threefold reps - positions from before a null move don't count", TAGS)
{
    chess::game::Position pos { };

    pos.make_move(from_alg(pos, "Nc3").value());
    pos.make_move(from_alg(pos, "Nc6").value());
    pos.make_move(from_alg(pos, "Nb1").value());
    pos.make_move(from_alg(pos, "Nb8").value());

    REQUIRE(pos.get_repetition_count() == 2uz);

    // 2 null moves in a row get back to the starting position, which would have been the third time
    pos.make_null_move();
    pos.make_null_move();

    REQUIRE(pos.get_repetition_count() == 1uz);
    REQUIRE_FALSE(pos.is_threefold_repetition());

    // positions after the null move still count
    pos.make_move(from_alg(pos, "Nc3").value());
    pos.make_move(from_alg(pos, "Nc6").value());
    pos.make_move(from_alg(pos, "Nb1").value());
    pos.make_move(from_alg(pos, "Nb8").value());

    REQUIRE(pos.get_repetition_count() == 2uz);
}

TEST_CASE("ThreefoldChecker - copies", TAGS)
{
    using chess::game::ThreefoldChecker;

    ThreefoldChecker checker;

    checker.reset(1uz);
    checker.push(2uz);
    checker.push(1uz);

    REQUIRE(checker.repetition_count() == 2uz);

    SECTION("A copy has the same history")
    {
        const ThreefoldChecker copy { checker }; // NOLINT(performance-unnecessary-copy-initialization)

        REQUIRE(copy.repetition_count() == 2uz);
    }

    SECTION("Changing a copy doesn't change the original")
    {
        auto copy = checker;

        copy.push(2uz);
        copy.push(1uz);

        REQUIRE(copy.is_threefold());
        REQUIRE(checker.repetition_count() == 2uz);

        copy = checker;

        REQUIRE(copy.repetition_count() == 2uz);
    }

    SECTION("Once the history is full, the oldest position is forgotten")
    {
        // 1 is the oldest position, & the history holds 101
        for (auto i = 0uz; i < 99uz; ++i)
            checker.push(3uz + i);

        checker.push(1uz);

        // the first 1 has been forgotten
        REQUIRE(checker.repetition_count() == 2uz);

        const auto copy = checker;

        REQUIRE(copy.repetition_count() == 2uz);
    }
}
