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

#include "notation/FENHelpers.hpp"
#include <array>
#include <cctype>
#include <expected>
#include <format>
#include <iterator>
#include <libchess/board/Bitboard.hpp>
#include <libchess/board/File.hpp>
#include <libchess/board/Pieces.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/game/CastlingRights.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <libutil/Strings.hpp>
#include <magic_enum/magic_enum.hpp>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

namespace chess::notation::fen_helpers {

using pieces::Color;
using std::string;
using std::string_view;

using magic_enum::enum_values;

namespace {

    void write_rank(
        const Position&   position,
        const board::Rank rank,
        string&           output)
    {
        using util::strings::write_integer;

        const auto whitePieces = position.whitePieces.occupied;
        const auto allOccupied = whitePieces | position.blackPieces.occupied;

        auto consecutiveEmpty { 0uz };

        for (const auto file : enum_values<board::File>()) {
            const Square square { .file = file, .rank = rank };

            if (not allOccupied.test(square)) {
                ++consecutiveEmpty;
                continue;
            }

            if (std::cmp_greater(consecutiveEmpty, 0)) {
                write_integer<1uz>(consecutiveEmpty, output);
                consecutiveEmpty = 0uz;
            }

            if (whitePieces.test(square)) {
                output.push_back(to_char(
                    position.whitePieces.get_piece_on(square).value(),
                    true));

                continue;
            }

            output.push_back(to_char(
                position.blackPieces.get_piece_on(square).value(),
                false));
        }

        if (std::cmp_greater(consecutiveEmpty, 0))
            write_integer<1uz>(consecutiveEmpty, output);

        if (rank != board::Rank::One)
            output.push_back('/');
    }

} // namespace

void write_piece_positions(
    const Position& position,
    string&         output)
{
    for (const auto rank : std::views::reverse(enum_values<board::Rank>()))
        write_rank(position, rank, output);
}

void write_castling_rights(
    const Position& position,
    string&         output)
{
    const auto whiteRights = position.whiteCastlingRights;
    const auto blackRights = position.blackCastlingRights;

    if (whiteRights.neither() and blackRights.neither()) {
        output.push_back('-');
        return;
    }

    // if all the castling rooks are on the H & A files, then KQkq is unambiguous (these
    // are always the outermost rooks, as X-FEN requires)
    if (whiteRights.has_standard_rook_files() and blackRights.has_standard_rook_files()) {
        if (whiteRights.kingside)
            output.push_back('K');

        if (whiteRights.queenside)
            output.push_back('Q');

        if (blackRights.kingside)
            output.push_back('k');

        if (blackRights.queenside)
            output.push_back('q');

        return;
    }

    // Shredder-FEN: the files of the castling rooks, uppercase for White

    auto upper_file_char = [](const board::File file) {
        return static_cast<char>(
            std::toupper(static_cast<unsigned char>(file_to_char(file))));
    };

    if (whiteRights.kingside)
        output.push_back(upper_file_char(whiteRights.kingsideRookFile));

    if (whiteRights.queenside)
        output.push_back(upper_file_char(whiteRights.queensideRookFile));

    if (blackRights.kingside)
        output.push_back(file_to_char(blackRights.kingsideRookFile));

    if (blackRights.queenside)
        output.push_back(file_to_char(blackRights.queensideRookFile));
}

void write_en_passant_target_square(
    const std::optional<Square> targetSquare,
    string&                     output)
{
    targetSquare
        .transform([&output](const Square epSquare) {
            output.push_back(file_to_char(epSquare.file));
            output.push_back(rank_to_char(epSquare.rank));

            return std::monostate { };
        })
        .or_else([&output] {
            output.push_back('-');

            return std::make_optional(std::monostate { });
        });
}

namespace {

    // returns the rest of the piece positions fragment that was left after parsing this rank
    [[nodiscard]] auto parse_rank(
        const board::Rank rank, string_view fenFragment, Position& position)
        -> std::expected<string_view, string>
    {
        const auto rankStart = Square { .file = board::File::A, .rank = rank }.index();
        const auto rankEnd   = rankStart + 8uz;

        auto index = rankStart;

        while (std::cmp_less(index, rankEnd)) {
            if (fenFragment.empty())
                return std::unexpected { "Unexpected end of piece positions FEN fragment" };

            switch (fenFragment.front()) {
                case 'p': position.blackPieces.pawns.set(index); break;
                case 'P': position.whitePieces.pawns.set(index); break;
                case 'n': position.blackPieces.knights.set(index); break;
                case 'N': position.whitePieces.knights.set(index); break;
                case 'b': position.blackPieces.bishops.set(index); break;
                case 'B': position.whitePieces.bishops.set(index); break;
                case 'r': position.blackPieces.rooks.set(index); break;
                case 'R': position.whitePieces.rooks.set(index); break;
                case 'q': position.blackPieces.queens.set(index); break;
                case 'Q': position.whitePieces.queens.set(index); break;
                case 'k': position.blackPieces.king.set(index); break;
                case 'K':
                    position.whitePieces.king.set(index);
                    break;

                    // NB. These are all 1 less because index is incremented down below
                case '1': break;
                case '2': ++index; break;
                case '3': index += 2uz; break;
                case '4': index += 3uz; break;
                case '5': index += 4uz; break;
                case '6': index += 5uz; break;
                case '7': index += 6uz; break;
                case '8': index += 7uz; break;

                case '/':
                    return fenFragment.substr(1uz);

                default:
                    return std::unexpected {
                        std::format(
                            "Unexpected char in piece positions FEN fragment: {}",
                            fenFragment.front())
                    };
            }

            ++index;
            fenFragment = fenFragment.substr(1uz);
        }

        if (not fenFragment.empty() and fenFragment.front() == '/')
            return fenFragment.substr(1uz);

        return fenFragment;
    }

} // namespace

auto parse_piece_positions(
    string_view fenFragment, Position& position)
    -> std::expected<void, string>
{
    for (const auto rank : std::views::reverse(enum_values<board::Rank>())) {
        const auto left = parse_rank(rank, fenFragment, position);

        if (not left.has_value())
            return std::unexpected { left.error() };

        fenFragment = left.value();
    }

    position.whitePieces.refresh_occupied();
    position.blackPieces.refresh_occupied();

    return { };
}

auto parse_side_to_move(
    const string_view fenFragment, Position& position)
    -> std::expected<void, string>
{
    if (std::cmp_not_equal(fenFragment.length(), 1)) {
        return std::unexpected {
            std::format(
                "Expected single character for side to move, got: {}",
                fenFragment)
        };
    }

    const bool isBlack = fenFragment.front() == 'b';

    position.sideToMove = isBlack ? Color::Black : Color::White;

    return { };
}

namespace {

    // finds the outermost rook on the given side of the king on the back rank, for X-FEN's K
    // & Q characters. Falls back to the H or A file if there's no such rook
    [[nodiscard]] auto find_outermost_rook(
        const board::Pieces& pieces, const Color color, const bool kingside)
        -> board::File
    {
        using board::File;

        const auto defaultFile = kingside ? File::H : File::A;

        if (pieces.king.none())
            return defaultFile;

        const auto rank = board::back_rank_for(color);

        const auto kingSquare = pieces.get_king_location();

        if (kingSquare.rank != rank)
            return defaultFile;

        const auto kingFile = std::to_underlying(kingSquare.file);

        if (kingside) {
            for (auto file = std::to_underlying(File::H); file > kingFile; --file)
                if (pieces.rooks.test(Square { .file = static_cast<File>(file), .rank = rank }))
                    return static_cast<File>(file);

            return defaultFile;
        }

        for (auto file = std::to_underlying(File::A); file < kingFile; ++file)
            if (pieces.rooks.test(Square { .file = static_cast<File>(file), .rank = rank }))
                return static_cast<File>(file);

        return defaultFile;
    }

    // sets the castling right for the rook on the given file. The rook is kingside if it's
    // on the kingside of the king
    void set_castling_right_for_file(
        game::CastlingRights& rights, const board::Pieces& pieces, const board::File file)
    {
        const auto kingFile = pieces.king.any() ? pieces.get_king_location().file : board::File::E;

        if (std::to_underlying(file) > std::to_underlying(kingFile)) {
            rights.kingside         = true;
            rights.kingsideRookFile = file;
        } else {
            rights.queenside         = true;
            rights.queensideRookFile = file;
        }
    }

    // returns true if the castling rights need Chess960 castling, that is, if an available
    // castling rook isn't on the H or A file. A king that isn't on the E file doesn't count on
    // its own, since standard FENs sometimes keep castling rights after the king has moved; a
    // GUI playing Chess960 turns on the UCI_Chess960 option, which makes every position Chess960
    [[nodiscard]] auto is_chess960_setup(const game::CastlingRights& rights) -> bool
    {
        return rights.either() and not rights.has_standard_rook_files();
    }

} // namespace

void parse_castling_rights(
    const string_view fenFragment, Position& position)
{
    position.whiteCastlingRights.king_moved();
    position.blackCastlingRights.king_moved();

    position.chess960 = false;

    if (fenFragment.contains('-'))
        return;

    auto& whiteRights = position.whiteCastlingRights;
    auto& blackRights = position.blackCastlingRights;

    // Shredder-FEN rook files are only used for Chess960
    bool hasRookFiles { false };

    for (const auto character : fenFragment) {
        switch (character) {
            case 'K':
                whiteRights.kingside         = true;
                whiteRights.kingsideRookFile = find_outermost_rook(position.whitePieces, Color::White, true);
                break;

            case 'Q':
                whiteRights.queenside         = true;
                whiteRights.queensideRookFile = find_outermost_rook(position.whitePieces, Color::White, false);
                break;

            case 'k':
                blackRights.kingside         = true;
                blackRights.kingsideRookFile = find_outermost_rook(position.blackPieces, Color::Black, true);
                break;

            case 'q':
                blackRights.queenside         = true;
                blackRights.queensideRookFile = find_outermost_rook(position.blackPieces, Color::Black, false);
                break;

            default: {
                // Shredder-FEN rook file
                hasRookFiles = true;

                [[maybe_unused]] const auto result
                    = board::file_from_char(character)
                          .transform([character, &position](const board::File file) {
                              const bool isWhite = std::isupper(static_cast<unsigned char>(character)) != 0;

                              if (isWhite)
                                  set_castling_right_for_file(position.whiteCastlingRights, position.whitePieces, file);
                              else
                                  set_castling_right_for_file(position.blackCastlingRights, position.blackPieces, file);

                              return std::monostate { };
                          });
            }
        }
    }

    position.chess960 = hasRookFiles
                     or is_chess960_setup(whiteRights)
                     or is_chess960_setup(blackRights);
}

void parse_en_passant_target_square(
    const string_view fenFragment, Position& position)
{
    if (fenFragment.contains('-')) {
        position.enPassantTargetSquare.reset();
        return;
    }

    [[maybe_unused]] const auto result
        = Square::from_string(fenFragment)
              .transform([&position](const Square epSqare) {
                  position.enPassantTargetSquare = epSqare;
              });
}

} // namespace chess::notation::fen_helpers
