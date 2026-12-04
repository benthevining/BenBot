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

#include <cassert>
#include <expected>
#include <format>
#include <libchess/board/Distances.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/notation/UCI.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <libutil/Strings.hpp>
#include <magic_enum/magic_enum.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace chess::notation {

using std::string;
using std::string_view;

using PieceType = pieces::Type;

inline constexpr string_view UCI_NULL_MOVE { "0000" };

auto to_uci(const Move move, const bool chess960) -> string
{
    if (move.is_null()) {
        [[unlikely]];
        return string { UCI_NULL_MOVE };
    }

    if (move.is_castling()) {
        const auto squares = move.castling_squares();

        return std::format("{}{}",
            squares.kingFrom,
            chess960 ? squares.rookFrom : squares.kingTo);
    }

    return move.promoted_type()
        .transform([move](const PieceType promotedType) {
            return std::format("{}{}{}",
                move.from(), move.to(),
                to_char(promotedType, false));
        })
        .or_else([move] {
            return std::make_optional(
                std::format("{}{}", move.from(), move.to()));
        })
        .value();
}

using MoveOrError = std::expected<Move, string>;

namespace {

    // a king move might be castling, written either as the king's move or as the king
    // capturing its own rook
    [[nodiscard]] auto parse_king_move(
        const Position& position, const board::Square from, const board::Square dest)
        -> Move
    {
        if (from.rank == dest.rank) {
            if (position.our_pieces().rooks.test(dest))
                return moves::castling(from, dest);

            // in Chess960 the king may already be on its castling destination, in which case
            // the king's move is written as a move to its own square
            if (from == dest)
                return position.get_castling_move(from.file == board::File::G);

            // a regular king move can only ever move 1 file
            if (std::cmp_greater(board::file_distance(from, dest), 1))
                return position.get_castling_move(
                    std::to_underlying(dest.file) > std::to_underlying(from.file));
        }

        return { from, dest, PieceType::King };
    }

} // namespace

auto from_uci(
    const Position& position, string_view text)
    -> MoveOrError
{
    using board::Square;

    text = util::strings::trim(text);

    if (text.empty())
        return std::unexpected { "Cannot parse UCI move from empty string" };

    if (text == UCI_NULL_MOVE)
        return Move { };

    return Square::from_string(text.substr(0uz, 2uz))
        .and_then([&text, &position](const Square from) {
            text = text.substr(2uz);

            return Square::from_string(text.substr(0uz, 2uz))
                .and_then([&text, &position, from](const Square dest) -> MoveOrError {
                    text = text.substr(2uz);

                    return position.our_pieces()
                        .get_piece_on(from)
                        .transform([text, from, dest, &position](const PieceType movedType) -> MoveOrError {
                            if (text.empty()) {
                                // non-promotion
                                if (movedType == PieceType::King)
                                    return parse_king_move(position, from, dest);

                                return Move { from, dest, movedType };
                            }

                            // promotion
                            assert(movedType == PieceType::Pawn);

                            return pieces::from_string(text)
                                .transform([from, dest](const PieceType promotedType) {
                                    return Move { from, dest, PieceType::Pawn, promotedType };
                                })
                                .transform_error([](const string_view parseError) {
                                    return std::format(
                                        "Error parsing promoted type: {}",
                                        parseError);
                                });
                        })
                        .value_or(
                            std::unexpected {
                                std::format(
                                    "No piece for color {} can move from square {}",
                                    magic_enum::enum_name(position.sideToMove), from) });
                });
        });
}

} // namespace chess::notation
