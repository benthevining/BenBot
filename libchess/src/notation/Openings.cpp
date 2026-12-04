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

#include "notation/OpeningsData.hpp"
#include <algorithm>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <expected>
#include <format>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/Algebraic.hpp>
#include <libchess/notation/Openings.hpp>
#include <libchess/notation/PGN.hpp>
#include <libutil/Strings.hpp>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace chess::notation {

using std::size_t;
using std::string;
using std::string_view;

namespace {

    using MoveSequence = std::vector<moves::Move>;

    // returns nullopt for the header line at the top of each TSV file, & for blank lines
    [[nodiscard]] auto parse_tsv_line(const string_view line) -> std::optional<Opening>
    {
        const auto firstTab = line.find('\t');

        if (firstTab == string_view::npos)
            return std::nullopt;

        const auto secondTab = line.find('\t', firstTab + 1uz);

        if (secondTab == string_view::npos)
            return std::nullopt;

        const auto eco = line.substr(0uz, firstTab);

        if (eco == "eco")
            return std::nullopt;

        return Opening {
            .eco  = eco,
            .name = line.substr(firstTab + 1uz, secondTab - firstTab - 1uz),
            .pgn  = util::strings::trim(line.substr(secondTab + 1uz))
        };
    }

    // a token such as "1." or "12."
    [[nodiscard]] auto is_move_number(const string_view token) -> bool
    {
        return token.ends_with('.');
    }

    [[nodiscard]] auto parse_moves(const string_view pgn)
        -> std::expected<MoveSequence, string>
    {
        MoveSequence moves;

        Position position { };

        for (const auto token : util::strings::words_view(pgn)) {
            if (token.empty() or is_move_number(token))
                continue;

            const auto move = from_alg(position, token);

            if (not move.has_value())
                return std::unexpected { std::format("Error parsing move '{}': {}", token, move.error()) };

            if (not std::ranges::contains(moves::generate(position), *move))
                return std::unexpected { std::format("Illegal move '{}'", token) };

            position.make_move(*move);

            moves.push_back(*move);
        }

        if (moves.empty())
            return std::unexpected { std::format("No moves in opening line '{}'", pgn) };

        return moves;
    }

    struct OpeningsTable final {
        // every opening line, in the order they appear in the data files
        std::vector<Opening> openings;

        // maps position hashes to indices in openings
        std::unordered_map<Position::Hash, size_t> indicesByHash;

        // the length of the longest opening line
        size_t maxPly { 0uz };

        [[nodiscard]] auto find(const Position& position) const -> std::optional<Opening>
        {
            if (const auto it = indicesByHash.find(position.hash);
                it != indicesByHash.end()) {
                return openings.at(it->second);
            }

            return std::nullopt;
        }
    };

    [[nodiscard]] auto build_table() -> OpeningsTable
    {
        OpeningsTable table;

        table.openings = util::strings::lines_view(detail::get_openings_tsv())
                       | std::views::transform(parse_tsv_line)
                       | std::views::filter([](const std::optional<Opening>& opening) { return opening.has_value(); })
                       | std::views::transform([](const std::optional<Opening>& opening) { return *opening; })
                       | std::ranges::to<std::vector>();

        table.indicesByHash.reserve(table.openings.size());

        for (const auto index : std::views::iota(0uz, table.openings.size())) {
            // the unit tests check that every line in the data parses
            const auto moves = parse_moves(table.openings[index].pgn);

            if (not moves.has_value())
                continue;

            table.maxPly = std::max(table.maxPly, moves->size());

            Position position { };

            for (const auto move : *moves)
                position.make_move(move);

            // if several lines reach the same position, the first one wins
            table.indicesByHash.try_emplace(position.hash, index);
        }

        return table;
    }

    // the table is built the first time it's needed, so that programs that
    // never classify openings don't pay for parsing the data
    [[nodiscard]] auto get_table() -> const OpeningsTable&
    {
        static const OpeningsTable table { build_table() };

        return table;
    }

    template <std::ranges::input_range Moves>
    [[nodiscard]] auto classify_moves(
        const Position& startingPosition, Moves&& moves)
        -> std::optional<Opening>
    {
        const auto& table = get_table();

        auto position { startingPosition };

        auto result = table.find(position);

        // no opening line is longer than maxPly, so there's no need to look any further
        for (const moves::Move move : std::forward<Moves>(moves) | std::views::take(table.maxPly)) {
            position.make_move(move);

            if (auto opening = table.find(position))
                result = opening;
        }

        return result;
    }

} // namespace

auto Opening::get_position() const -> std::expected<Position, string>
{
    return parse_moves(pgn)
        .transform([](const MoveSequence& moves) {
            Position position { };

            for (const auto move : moves)
                position.make_move(move);

            return position;
        });
}

auto get_all_openings() -> std::span<const Opening>
{
    return get_table().openings;
}

auto find_opening(const Position& position) -> std::optional<Opening>
{
    return get_table().find(position);
}

auto classify_opening(
    const Position& startingPosition, const std::span<const moves::Move> moves)
    -> std::optional<Opening>
{
    return classify_moves(startingPosition, moves);
}

auto classify_opening(const GameRecord& game) -> std::optional<Opening>
{
    return classify_moves(
        game.get_starting_position(),
        game.moves.moves | std::views::transform(&GameRecord::Move::move));
}

auto fill_opening_tags(GameRecord& game) -> bool
{
    const auto opening = classify_opening(game);

    if (not opening.has_value())
        return false;

    const auto fill_tag = [&game](const string& key, const string_view value) {
        if (auto& tag = game.metadata[key]; tag.empty())
            tag = value;
    };

    fill_tag("ECO", opening->eco);
    fill_tag("Opening", opening->name);

    return true;
}

} // namespace chess::notation
