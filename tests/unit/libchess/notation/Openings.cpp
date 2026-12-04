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
#include <libchess/moves/Move.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/Openings.hpp>
#include <libchess/notation/PGN.hpp>
#include <optional>
#include <string_view>
#include <vector>

inline constexpr auto TAGS { "[notation][Openings]" };

using chess::game::Position;
using chess::moves::Move;
using chess::notation::classify_opening;
using chess::notation::fill_opening_tags;
using chess::notation::find_opening;
using chess::notation::from_alg;
using chess::notation::from_pgn;
using chess::notation::get_all_openings;
using chess::notation::Opening;

namespace {

[[nodiscard]] auto classify_pgn(const std::string_view pgn) -> std::optional<Opening>
{
    return classify_opening(from_pgn(pgn).value());
}

} // namespace

TEST_CASE("Openings - well known openings", TAGS)
{
    SECTION("Ruy Lopez")
    {
        const auto opening = classify_pgn("1. e4 e5 2. Nf3 Nc6 3. Bb5 *");

        REQUIRE(opening.has_value());
        REQUIRE(opening->eco == "C60");
        REQUIRE(opening->name == "Ruy Lopez");
        REQUIRE(opening->pgn == "1. e4 e5 2. Nf3 Nc6 3. Bb5");
    }

    SECTION("Nimzo-Indian")
    {
        const auto opening = classify_pgn("1. d4 Nf6 2. c4 e6 3. Nc3 Bb4 *");

        REQUIRE(opening.has_value());
        REQUIRE(opening->eco == "E20");
        REQUIRE(opening->name == "Nimzo-Indian Defense");
    }

    SECTION("Sicilian")
    {
        const auto opening = classify_pgn("1. e4 c5 *");

        REQUIRE(opening.has_value());
        REQUIRE(opening->eco == "B20");
        REQUIRE(opening->name == "Sicilian Defense");
    }

    SECTION("Najdorf")
    {
        const auto opening = classify_pgn("1. e4 c5 2. Nf3 d6 3. d4 cxd4 4. Nxd4 Nf6 5. Nc3 a6 *");

        REQUIRE(opening.has_value());
        REQUIRE(opening->eco == "B90");
        REQUIRE(opening->name == "Sicilian Defense: Najdorf Variation");
    }
}

TEST_CASE("Openings - transpositions", TAGS)
{
    // the data lists the Nimzo-Indian as 1. d4 Nf6 2. c4 e6 3. Nc3 Bb4
    const auto opening = classify_pgn("1. c4 e6 2. Nc3 Nf6 3. d4 Bb4 *");

    REQUIRE(opening.has_value());
    REQUIRE(opening->eco == "E20");
    REQUIRE(opening->name == "Nimzo-Indian Defense");
}

TEST_CASE("Openings - the deepest known position is kept", TAGS)
{
    SECTION("Game leaves theory")
    {
        // 2. Qh5 isn't a named line, so this stays a Sicilian
        const auto opening = classify_pgn("1. e4 c5 2. Qh5 Nc6 3. Qh4 Nf6 4. Qh3 e6 *");

        REQUIRE(opening.has_value());
        REQUIRE(opening->eco == "B20");
        REQUIRE(opening->name == "Sicilian Defense");
    }

    SECTION("Later moves refine the classification")
    {
        const auto opening = classify_pgn("1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. Kf1 *");

        REQUIRE(opening.has_value());
        REQUIRE(opening->eco.starts_with('C'));
        REQUIRE(opening->name.starts_with("Ruy Lopez"));
        REQUIRE(opening->name != "Ruy Lopez");
    }
}

TEST_CASE("Openings - no classification", TAGS)
{
    SECTION("No moves")
    {
        REQUIRE(not classify_pgn("*").has_value());
        REQUIRE(not classify_opening(Position { }, { }).has_value());
        REQUIRE(not find_opening(Position { }).has_value());
    }

    SECTION("Move sequence")
    {
        Position position { };

        std::vector<Move> moves;

        for (const auto* san : { "e4", "e5", "Nf3", "Nc6", "Bb5" }) {
            const auto move = from_alg(position, san).value();

            moves.push_back(move);
            position.make_move(move);
        }

        const auto opening = classify_opening(Position { }, moves);

        REQUIRE(opening.has_value());
        REQUIRE(opening->eco == "C60");

        REQUIRE(find_opening(position)->eco == "C60");
    }
}

TEST_CASE("Openings - fill PGN tags", TAGS)
{
    SECTION("Missing tags are added")
    {
        auto game = from_pgn("1. e4 c5 *").value();

        REQUIRE(fill_opening_tags(game));

        REQUIRE(game.metadata.at("ECO") == "B20");
        REQUIRE(game.metadata.at("Opening") == "Sicilian Defense");
    }

    SECTION("Existing tags are kept")
    {
        auto game = from_pgn(R"([ECO "A00"]

1. e4 c5 *)")
                        .value();

        REQUIRE(fill_opening_tags(game));

        REQUIRE(game.metadata.at("ECO") == "A00");
        REQUIRE(game.metadata.at("Opening") == "Sicilian Defense");
    }

    SECTION("Unclassified game")
    {
        auto game = from_pgn("*").value();

        REQUIRE(not fill_opening_tags(game));

        REQUIRE(not game.metadata.contains("ECO"));
        REQUIRE(not game.metadata.contains("Opening"));
    }
}

TEST_CASE("Openings - every line in the data is valid", TAGS)
{
    const auto openings = get_all_openings();

    REQUIRE(openings.size() > 3000uz);

    for (const auto& opening : openings) {
        INFO(opening.eco << " " << opening.name << ": " << opening.pgn);

        REQUIRE(opening.eco.size() == 3uz);
        REQUIRE(not opening.name.empty());

        const auto position = opening.get_position();

        REQUIRE(position.has_value());

        // the data has no 2 lines that reach the same position, so the
        // lookup should find this exact line
        const auto found = find_opening(*position);

        REQUIRE(found.has_value());
        REQUIRE(found->pgn == opening.pgn);
    }
}
