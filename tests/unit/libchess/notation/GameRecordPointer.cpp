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
#include <cstddef> // IWYU pragma: keep - for size_t
#include <initializer_list>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/FEN.hpp>
#include <libchess/notation/PGN.hpp>
#include <string_view>
#include <vector>

inline constexpr auto TAGS { "[notation][PGN][GameRecord][Pointer]" };

using chess::game::Position;
using chess::notation::from_alg;
using chess::notation::from_fen;
using chess::notation::from_pgn;
using chess::notation::GameRecord;
using chess::notation::NAG;
using Pointer = GameRecord::Pointer;

namespace {

// a main line with comments & NAGs, two variations of the 3rd move, & a nested variation in each
constexpr std::string_view PGN_WITH_VARIATIONS {
    R"([Event "?"]
[Result "*"]

1.e4 e5 2.Nf3 Nc6 3.Bb5 $1 {The Ruy Lopez.} (3.Bc4 {The Italian.} 3...Bc5 (3...Nf6 $5 4.Ng5) 4.c3) (3.d4 exd4 4.Nxd4 (4.Bf4) 4...Nxd4) 3...a6 $6 4.Ba4 *)"
};

[[nodiscard]] auto play_moves(
    Position position, const std::initializer_list<std::string_view> sanMoves)
    -> Position
{
    for (const auto san : sanMoves)
        position.make_move(from_alg(position, san).value());

    return position;
}

[[nodiscard]] auto get_moves(
    Position position, const std::initializer_list<std::string_view> sanMoves)
    -> std::vector<chess::moves::Move>
{
    std::vector<chess::moves::Move> result;

    for (const auto san : sanMoves) {
        const auto move = from_alg(position, san).value();

        result.emplace_back(move);
        position.make_move(move);
    }

    return result;
}

// walks forward from the start of the main line
[[nodiscard]] auto main_line_ptr(const GameRecord& game, const std::size_t ply) -> Pointer
{
    auto ptr = Pointer::start();

    for (auto idx { 0uz }; idx < ply; ++idx)
        ptr = ptr.next(game).value();

    return ptr;
}

} // namespace

TEST_CASE("GameRecord::Pointer - empty game", TAGS)
{
    const auto game = from_pgn({ }).value();

    const auto start = Pointer::start();

    REQUIRE(start == Pointer { });
    REQUIRE(start == Pointer::main_line_end(game));
    REQUIRE(start.is_valid(game));
    REQUIRE(start.is_start());
    REQUIRE(start.is_main_line());
    REQUIRE(start.get_variation_depth() == 0uz);
    REQUIRE(start.get_path().empty());
    REQUIRE(start.get_ply() == 0uz);
    REQUIRE(start.get_ply_in_line() == 0uz);

    REQUIRE(start.get_move(game) == nullptr);
    REQUIRE(start.get_next_move(game) == nullptr);
    REQUIRE(start.get_variations(game).empty());
    REQUIRE(start.get_moves(game).empty());
    REQUIRE(start.get_position(game) == Position { });
    REQUIRE(start.get_move_number(game) == 1uz);
    REQUIRE(&start.get_line(game) == &game.moves);

    REQUIRE(not start.next(game).has_value());
    REQUIRE(not start.previous().has_value());
    REQUIRE(not start.enter_variation(game, 0uz).has_value());
    REQUIRE(not start.enter_move_variation(game, 0uz).has_value());
    REQUIRE(not start.exit_variation().has_value());
    REQUIRE(start.line_start() == start);
    REQUIRE(start.line_end(game) == start);
}

TEST_CASE("GameRecord::Pointer - empty game with a custom starting position", TAGS)
{
    const auto startPos = from_fen("5r2/4k3/8/3R2n1/2K5/8/8/8 b - - 0 7").value();

    const auto game = GameRecord::from_starting_position(startPos);

    const auto start = Pointer::start();

    REQUIRE(start == Pointer::main_line_end(game));
    REQUIRE(start.get_position(game) == startPos);
    REQUIRE(start.get_move_number(game) == 7uz);
}

TEST_CASE("GameRecord::Pointer - walking the main line", TAGS)
{
    const auto game = from_pgn(R"([Result "*"]

1.e4 e5 2.Nf3 Nc6 3.Bb5 a6 4.Ba4 *)")
                          .value();

    static constexpr std::array sanMoves {
        "e4", "e5", "Nf3", "Nc6", "Bb5", "a6", "Ba4"
    };

    static constexpr std::array moveNumbers {
        1uz, 1uz, 2uz, 2uz, 3uz, 3uz, 4uz
    };

    const auto end = Pointer::main_line_end(game);

    REQUIRE(end.get_ply() == sanMoves.size());
    REQUIRE(end.get_position(game) == game.get_final_position());

    SECTION("Forwards")
    {
        auto ptr      = Pointer::start();
        auto position = game.get_starting_position();

        for (auto idx { 0uz }; idx < sanMoves.size(); ++idx) {
            REQUIRE(ptr.get_next_move(game) == &game.moves.moves.at(idx));

            const auto next = ptr.next(game);

            REQUIRE(next.has_value());
            REQUIRE(*next != ptr);

            ptr = *next;

            position.make_move(from_alg(position, sanMoves.at(idx)).value());

            REQUIRE(ptr.is_valid(game));
            REQUIRE(ptr.is_main_line());
            REQUIRE(not ptr.is_start());
            REQUIRE(ptr.get_ply() == idx + 1uz);
            REQUIRE(ptr.get_ply_in_line() == idx + 1uz);
            REQUIRE(ptr.get_position(game) == position);
            REQUIRE(ptr.get_move(game) == &game.moves.moves.at(idx));
            REQUIRE(ptr.get_move_number(game) == moveNumbers.at(idx));
            REQUIRE(ptr.get_moves(game).size() == idx + 1uz);
            REQUIRE(ptr.line_start() == Pointer::start());
            REQUIRE(ptr.line_end(game) == end);
            REQUIRE(not ptr.exit_variation().has_value());
        }

        REQUIRE(ptr == end);
        REQUIRE(not ptr.next(game).has_value());
        REQUIRE(ptr.get_next_move(game) == nullptr);
        REQUIRE(ptr.get_variations(game).empty());
        REQUIRE(not ptr.enter_variation(game, 0uz).has_value());
    }

    SECTION("Backwards")
    {
        auto ptr = end;

        for (auto ply { sanMoves.size() }; ply > 0uz; --ply) {
            REQUIRE(ptr == main_line_ptr(game, ply));

            ptr = ptr.previous().value();

            REQUIRE(ptr.get_ply() == ply - 1uz);
        }

        REQUIRE(ptr == Pointer::start());
        REQUIRE(ptr.is_start());
        REQUIRE(ptr.get_position(game) == Position { });
        REQUIRE(not ptr.previous().has_value());
    }
}

TEST_CASE("GameRecord::Pointer - comments & NAGs", TAGS)
{
    const auto game = from_pgn(PGN_WITH_VARIATIONS).value();

    const auto bb5 = main_line_ptr(game, 5uz);

    const auto* move = bb5.get_move(game);

    REQUIRE(move != nullptr);
    REQUIRE(move->comment == "The Ruy Lopez.");
    REQUIRE(move->nags == std::vector { NAG::Good });

    const auto a6 = bb5.next(game).value();

    move = a6.get_move(game);

    REQUIRE(move != nullptr);
    REQUIRE(move->comment.empty());
    REQUIRE(move->nags == std::vector { NAG::Dubious });

    const auto bc4 = main_line_ptr(game, 4uz).enter_variation(game, 0uz).value();

    REQUIRE(bc4.get_move(game)->comment == "The Italian.");
    REQUIRE(bc4.get_move(game)->nags.empty());

    const auto nf6 = bc4.enter_variation(game, 0uz).value();

    REQUIRE(nf6.get_move(game)->comment.empty());
    REQUIRE(nf6.get_move(game)->nags == std::vector { NAG::Interesting });
}

TEST_CASE("GameRecord::Pointer - variations", TAGS)
{
    const auto game = from_pgn(PGN_WITH_VARIATIONS).value();

    REQUIRE(Pointer::main_line_end(game).get_ply() == 7uz);

    const Position startPos { };

    // the point before 3.Bb5, where both variations branch off
    const auto branchPoint = main_line_ptr(game, 4uz);

    REQUIRE(branchPoint.get_next_move(game) == &game.moves.moves.at(4uz));

    const auto variations = branchPoint.get_variations(game);

    REQUIRE(variations.size() == 2uz);
    REQUIRE(variations.data() == game.moves.moves.at(4uz).variations.data());

    REQUIRE(not branchPoint.enter_variation(game, 2uz).has_value());

    // the other main line points have no variations
    REQUIRE(main_line_ptr(game, 3uz).get_variations(game).empty());
    REQUIRE(main_line_ptr(game, 5uz).get_variations(game).empty());

    SECTION("Entering & walking a variation")
    {
        const auto bc4 = branchPoint.enter_variation(game, 0uz).value();

        REQUIRE(bc4.is_valid(game));
        REQUIRE(not bc4.is_main_line());
        REQUIRE(not bc4.is_start());
        REQUIRE(bc4.get_variation_depth() == 1uz);
        REQUIRE(bc4.get_path().size() == 1uz);
        REQUIRE(bc4.get_path().front() == Pointer::Branch { .moveIndex = 4uz, .variationIndex = 0uz });
        REQUIRE(bc4.get_ply() == 5uz);
        REQUIRE(bc4.get_ply_in_line() == 1uz);
        REQUIRE(bc4.get_move_number(game) == 3uz);
        REQUIRE(&bc4.get_line(game) == &variations.front());
        REQUIRE(bc4.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "Bc4" }));
        REQUIRE(bc4.get_moves(game) == get_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "Bc4" }));

        // the position before a variation's first move matches its stored starting position
        REQUIRE(branchPoint.get_position(game) == variations.front().startingPosition);

        REQUIRE(bc4 != main_line_ptr(game, 5uz));
        REQUIRE(bc4.line_start() == bc4);
        REQUIRE(bc4.previous() == branchPoint);
        REQUIRE(bc4.exit_variation() == branchPoint);

        const auto bc5 = bc4.next(game).value();

        REQUIRE(bc5.get_ply() == 6uz);
        REQUIRE(bc5.get_move_number(game) == 3uz);
        REQUIRE(bc5.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "Bc4", "Bc5" }));
        REQUIRE(bc5.previous() == bc4);
        REQUIRE(bc5.line_start() == bc4);
        REQUIRE(bc5.exit_variation() == branchPoint);

        const auto c3 = bc5.next(game).value();

        REQUIRE(c3.get_move_number(game) == 4uz);
        REQUIRE(c3.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "Bc4", "Bc5", "c3" }));
        REQUIRE(c3 == bc4.line_end(game));
        REQUIRE(c3 == bc5.line_end(game));
        REQUIRE(not c3.next(game).has_value());
        REQUIRE(c3.get_next_move(game) == nullptr);
    }

    SECTION("Nested variations")
    {
        const auto bc4 = branchPoint.enter_variation(game, 0uz).value();

        // 3...Nf6 is an alternative to 3...Bc5
        REQUIRE(bc4.get_variations(game).size() == 1uz);
        REQUIRE(not bc4.enter_variation(game, 1uz).has_value());

        const auto nf6 = bc4.enter_variation(game, 0uz).value();

        REQUIRE(nf6.get_variation_depth() == 2uz);
        REQUIRE(nf6.get_path().back() == Pointer::Branch { .moveIndex = 1uz, .variationIndex = 0uz });
        REQUIRE(nf6.get_ply() == 6uz);
        REQUIRE(nf6.get_ply_in_line() == 1uz);
        REQUIRE(nf6.get_move_number(game) == 3uz);
        REQUIRE(nf6.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "Bc4", "Nf6" }));

        const auto ng5 = nf6.next(game).value();

        REQUIRE(ng5.get_ply() == 7uz);
        REQUIRE(ng5.get_move_number(game) == 4uz);
        REQUIRE(ng5.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "Bc4", "Nf6", "Ng5" }));
        REQUIRE(ng5.get_moves(game) == get_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "Bc4", "Nf6", "Ng5" }));
        REQUIRE(not ng5.next(game).has_value());
        REQUIRE(ng5.line_end(game) == ng5);
        REQUIRE(ng5.line_start() == nf6);

        // leaving the nested variation returns to the point in the parent variation before 3...Bc5
        REQUIRE(ng5.exit_variation() == bc4);
        REQUIRE(nf6.previous() == bc4);

        // & leaving that variation returns to the main line before 3.Bb5
        REQUIRE(ng5.exit_variation()->exit_variation() == branchPoint);

        // walking all the way back
        auto ptr = ng5;

        for (auto ply { ng5.get_ply() }; ply > 0uz; --ply)
            ptr = ptr.previous().value();

        REQUIRE(ptr == Pointer::start());
    }

    SECTION("Second variation & its nested variation")
    {
        const auto d4 = branchPoint.enter_variation(game, 1uz).value();

        REQUIRE(d4.get_path().front() == Pointer::Branch { .moveIndex = 4uz, .variationIndex = 1uz });
        REQUIRE(&d4.get_line(game) == &variations.back());
        REQUIRE(d4.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "d4" }));
        REQUIRE(d4 != branchPoint.enter_variation(game, 0uz));

        const auto exd4 = d4.next(game).value();

        REQUIRE(exd4.get_next_move(game)->comment.empty());

        // 4.Bf4 is an alternative to 4.Nxd4
        REQUIRE(exd4.get_variations(game).size() == 1uz);

        const auto bf4 = exd4.enter_variation(game, 0uz).value();

        REQUIRE(bf4.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "d4", "exd4", "Bf4" }));
        REQUIRE(not bf4.next(game).has_value());
        REQUIRE(bf4.exit_variation() == exd4);

        const auto end = d4.line_end(game);

        REQUIRE(end.get_ply_in_line() == 4uz);
        REQUIRE(end.get_ply() == 8uz);
        REQUIRE(end.get_position(game) == play_moves(startPos, { "e4", "e5", "Nf3", "Nc6", "d4", "exd4", "Nxd4", "Nxd4" }));
        REQUIRE(end.line_start() == d4);
        REQUIRE(end.exit_variation() == branchPoint);
    }
}

TEST_CASE("GameRecord::Pointer - variations of the move that led here", TAGS)
{
    const auto game = from_pgn(PGN_WITH_VARIATIONS).value();

    const auto branchPoint = main_line_ptr(game, 4uz);
    const auto bb5         = main_line_ptr(game, 5uz);

    // from the point after a move, its variations are alternatives to that move
    REQUIRE(bb5.get_move(game)->variations.size() == 2uz);
    REQUIRE(bb5.enter_move_variation(game, 0uz) == branchPoint.enter_variation(game, 0uz));
    REQUIRE(bb5.enter_move_variation(game, 1uz) == branchPoint.enter_variation(game, 1uz));
    REQUIRE(not bb5.enter_move_variation(game, 2uz).has_value());

    // moves without variations
    REQUIRE(not main_line_ptr(game, 4uz).enter_move_variation(game, 0uz).has_value());
    REQUIRE(not Pointer::main_line_end(game).enter_move_variation(game, 0uz).has_value());

    // 3...Nf6 is an alternative to 3...Bc5
    const auto bc5 = branchPoint.enter_variation(game, 0uz)->next(game).value();

    REQUIRE(bc5.enter_move_variation(game, 0uz) == branchPoint.enter_variation(game, 0uz)->enter_variation(game, 0uz));
}

TEST_CASE("GameRecord::Pointer - variation of a variation's first move", TAGS)
{
    // 2.f4 is an alternative to 2.Nc3, which is itself an alternative to 2.Nf3
    const auto game = from_pgn(
        "1.e4 e5 2.Nf3 (2.Nc3 (2.f4 exf4 3.Nf3) 2...Nf6) 2...Nc6 *")
                          .value();

    const Position startPos { };

    const auto branchPoint = main_line_ptr(game, 2uz);

    const auto nc3 = branchPoint.enter_variation(game, 0uz).value();

    REQUIRE(nc3.get_ply_in_line() == 1uz);

    // the point before 2.Nc3 is in the main line, so its variations can't be reached with enter_variation()
    REQUIRE(nc3.get_variations(game).empty());
    REQUIRE(nc3.get_move(game)->variations.size() == 1uz);

    const auto f4 = nc3.enter_move_variation(game, 0uz).value();

    REQUIRE(f4.is_valid(game));
    REQUIRE(f4.get_variation_depth() == 2uz);
    REQUIRE(f4.get_path().back() == Pointer::Branch { .moveIndex = 0uz, .variationIndex = 0uz });
    REQUIRE(f4.get_ply() == 3uz);
    REQUIRE(f4.get_ply_in_line() == 1uz);
    REQUIRE(f4.get_move_number(game) == 2uz);
    REQUIRE(f4.get_position(game) == play_moves(startPos, { "e4", "e5", "f4" }));
    REQUIRE(f4.get_moves(game) == get_moves(startPos, { "e4", "e5", "f4" }));
    REQUIRE(f4 != nc3);

    // leaving the variation goes all the way back to the main line
    REQUIRE(f4.previous() == branchPoint);
    REQUIRE(f4.exit_variation() == branchPoint);

    const auto nf3 = f4.next(game)->next(game).value();

    REQUIRE(nf3.get_position(game) == play_moves(startPos, { "e4", "e5", "f4", "exf4", "Nf3" }));
    REQUIRE(nf3.get_move_number(game) == 3uz);
    REQUIRE(nf3 == f4.line_end(game));
    REQUIRE(nf3.line_start() == f4);
    REQUIRE(nf3.exit_variation() == branchPoint);

    // walking all the way back
    auto ptr = nf3;

    for (auto ply { nf3.get_ply() }; ply > 0uz; --ply)
        ptr = ptr.previous().value();

    REQUIRE(ptr == Pointer::start());
}

TEST_CASE("GameRecord::Pointer - equality", TAGS)
{
    const auto game = from_pgn(PGN_WITH_VARIATIONS).value();

    // reach the same point by two different routes
    const auto viaStart = main_line_ptr(game, 4uz)
                              .enter_variation(game, 0uz)
                              ->next(game)
                              .value();

    const auto viaEnd = Pointer::main_line_end(game)
                            .previous()
                            ->previous()
                            ->previous()
                            ->enter_variation(game, 0uz)
                            ->line_end(game)
                            .previous()
                            .value();

    REQUIRE(viaStart == viaEnd);

    // same ply, different lines
    REQUIRE(viaStart.get_ply() == main_line_ptr(game, 6uz).get_ply());
    REQUIRE(viaStart != main_line_ptr(game, 6uz));

    REQUIRE(viaStart.get_ply() == main_line_ptr(game, 4uz).enter_variation(game, 1uz)->next(game)->get_ply());
    REQUIRE(viaStart != main_line_ptr(game, 4uz).enter_variation(game, 1uz)->next(game));

    // the start of a variation is the same as the branch point in its parent line
    REQUIRE(viaStart.line_start().previous() == main_line_ptr(game, 4uz));
}

TEST_CASE("GameRecord::Pointer - custom starting position", TAGS)
{
    const auto game = from_pgn(R"(
[FEN "5r2/4k3/8/3R2n1/2K5/8/8/8 b - - 0 1"]
[Setup "1"]

1...Ne6 (1...Nf3 2.Rd3) 2.Re5)")
                          .value();

    const auto startPos = from_fen("5r2/4k3/8/3R2n1/2K5/8/8/8 b - - 0 1").value();

    const auto start = Pointer::start();

    REQUIRE(start.get_position(game) == startPos);
    REQUIRE(start.get_move_number(game) == 1uz);

    const auto ne6 = start.next(game).value();

    REQUIRE(ne6.get_move_number(game) == 1uz);
    REQUIRE(ne6.get_position(game) == play_moves(startPos, { "Ne6" }));

    const auto re5 = ne6.next(game).value();

    REQUIRE(re5.get_move_number(game) == 2uz);
    REQUIRE(re5 == Pointer::main_line_end(game));
    REQUIRE(re5.get_position(game) == game.get_final_position());

    const auto nf3 = start.enter_variation(game, 0uz).value();

    REQUIRE(nf3.get_move_number(game) == 1uz);
    REQUIRE(nf3.previous() == start);

    const auto rd3 = nf3.next(game).value();

    REQUIRE(rd3.get_move_number(game) == 2uz);
    REQUIRE(rd3.get_position(game) == play_moves(startPos, { "Nf3", "Rd3" }));
}

TEST_CASE("GameRecord::Pointer - copied games", TAGS)
{
    const auto game = from_pgn(PGN_WITH_VARIATIONS).value();

    const auto ptr = main_line_ptr(game, 4uz).enter_variation(game, 1uz)->line_end(game);

    const auto copy = game; // NOLINT(performance-unnecessary-copy-initialization)

    REQUIRE(ptr.is_valid(copy));
    REQUIRE(ptr.get_position(copy) == ptr.get_position(game));
    REQUIRE(&ptr.get_line(copy) != &ptr.get_line(game));
}

TEST_CASE("GameRecord::Pointer - invalidation", TAGS)
{
    auto game = from_pgn(PGN_WITH_VARIATIONS).value();

    const auto end         = Pointer::main_line_end(game);
    const auto inVar       = main_line_ptr(game, 4uz).enter_variation(game, 0uz)->line_end(game);
    const auto inNested    = main_line_ptr(game, 4uz).enter_variation(game, 0uz)->enter_variation(game, 0uz).value();
    const auto inSecondVar = main_line_ptr(game, 4uz).enter_variation(game, 1uz).value();

    REQUIRE(end.is_valid(game));
    REQUIRE(inVar.is_valid(game));
    REQUIRE(inNested.is_valid(game));
    REQUIRE(inSecondVar.is_valid(game));

    SECTION("Editing comments & NAGs doesn't invalidate pointers")
    {
        game.moves.moves.at(4uz).comment = "Changed";
        game.moves.moves.at(4uz).nags.clear();

        REQUIRE(end.is_valid(game));
        REQUIRE(inVar.is_valid(game));
        REQUIRE(inNested.is_valid(game));
        REQUIRE(main_line_ptr(game, 5uz).get_move(game)->comment == "Changed");
    }

    SECTION("Appending moves doesn't invalidate pointers")
    {
        auto pos = end.get_position(game);

        game.moves.moves.emplace_back(from_alg(pos, "Nf6").value());

        REQUIRE(end.is_valid(game));
        REQUIRE(inVar.is_valid(game));
        REQUIRE(end != Pointer::main_line_end(game));
        REQUIRE(end.next(game) == Pointer::main_line_end(game));
    }

    SECTION("Removing moves invalidates pointers after them")
    {
        game.moves.moves.pop_back();

        REQUIRE(not end.is_valid(game));
        REQUIRE(inVar.is_valid(game));
        REQUIRE_THROWS(end.get_position(game));
    }

    SECTION("Removing variations invalidates pointers into them")
    {
        game.moves.moves.at(4uz).variations.pop_back();

        REQUIRE(end.is_valid(game));
        REQUIRE(inVar.is_valid(game));
        REQUIRE(inNested.is_valid(game));
        REQUIRE(not inSecondVar.is_valid(game));

        game.moves.moves.at(4uz).variations.clear();

        REQUIRE(end.is_valid(game));
        REQUIRE(not inVar.is_valid(game));
        REQUIRE(not inNested.is_valid(game));
        REQUIRE_THROWS(inNested.get_position(game));
    }

    SECTION("Pointers are invalid for an empty game")
    {
        const GameRecord empty;

        REQUIRE(Pointer::start().is_valid(empty));
        REQUIRE(not end.is_valid(empty));
        REQUIRE(not inVar.is_valid(empty));
    }
}
