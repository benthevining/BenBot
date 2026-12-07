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
#include <cassert>
#include <cctype>
#include <cstdint>
#include <expected>
#include <format>
#include <libchess/board/File.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/notation/Descriptive.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <libchess/pieces/UTF8.hpp>
#include <libutil/Strings.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace chess::notation {

using board::File;
using board::Rank;
using board::Square;
using pieces::Color;
using PieceType = pieces::Type;
using std::string;
using std::string_view;

namespace {

    // a set of files, where bit N is set if File N is included
    using FileMask = std::uint_least8_t;

    inline constexpr FileMask ALL_FILES { 0xFF };
    inline constexpr FileMask QUEENSIDE_FILES { 0x0F }; // QR, QN, QB & Q files
    inline constexpr FileMask KINGSIDE_FILES { 0xF0 };  // K, KB, KN & KR files

    [[nodiscard, gnu::const]] constexpr auto file_mask(const File file) noexcept -> FileMask
    {
        return static_cast<FileMask>(1U << std::to_underlying(file));
    }

    // descriptive file names, indexed by File
    inline constexpr std::array<string_view, 8uz> FILE_NAMES {
        "QR", "QN", "QB", "Q", "K", "KB", "KN", "KR"
    };

    // ranks are counted from the moving side's point of view
    [[nodiscard, gnu::const]] constexpr auto relative_rank_number(
        const Rank rank, const Color color) noexcept -> int
    {
        const auto index = static_cast<int>(std::to_underlying(rank));

        return color == Color::White ? index + 1 : 8 - index;
    }

    [[nodiscard]] auto square_name(const Square square, const Color color) -> string
    {
        return std::format(
            "{}{}",
            FILE_NAMES.at(std::to_underlying(square.file)),
            relative_rank_number(square.rank, color));
    }

    // A set of squares that a move's starting or target square must be in.
    // Squares in descriptive notation can be partially specified, for example
    // "B3" means either QB3 or KB3, & a "KR" piece qualifier only constrains
    // the file.
    struct SquareFilter final {
        FileMask files { ALL_FILES };

        std::optional<Rank> rank;

        [[nodiscard]] static constexpr auto exactly(const Square square) noexcept -> SquareFilter
        {
            return {
                .files = file_mask(square.file),
                .rank  = square.rank
            };
        }

        [[nodiscard]] constexpr auto matches(const Square square) const noexcept -> bool
        {
            return (files & file_mask(square.file)) != 0
               and (not rank.has_value() or *rank == square.rank);
        }
    };

    // A piece type, optionally qualified by the file or side of the board it's on,
    // such as "P", "QBP" or "KR"
    struct PieceFilter final {
        PieceType type { PieceType::Pawn };

        FileMask files { ALL_FILES };
    };

    // Describes the set of legal moves that a descriptive notation string can refer to.
    // Castling is handled separately.
    struct MoveDescription final {
        PieceType piece { PieceType::Pawn };

        SquareFilter from;

        // set if & only if the move is a capture
        std::optional<PieceFilter> captured;

        SquareFilter to;

        std::optional<PieceType> promotedType;
    };

    [[nodiscard]] auto get_captured_type(
        const Position& position, const Move move) -> PieceType
    {
        if (position.is_en_passant(move))
            return PieceType::Pawn;

        const auto captured = position.their_pieces().get_piece_on(move.to());

        assert(captured.has_value());

        return captured.value_or(PieceType::Pawn);
    }

    [[nodiscard]] auto describes(
        const MoveDescription& description, const Position& position, const Move move)
        -> bool
    {
        if (position.is_castling(move)
            or move.piece() != description.piece
            or move.promoted_type() != description.promotedType
            or not description.from.matches(move.from())
            or not description.to.matches(move.to()))
            return false;

        if (not position.is_capture(move))
            return not description.captured.has_value();

        if (not description.captured.has_value())
            return false;

        // NB. an en passant capture takes a pawn on the same file as the target square
        return description.captured->type == get_captured_type(position, move)
           and (description.captured->files & file_mask(move.to().file)) != 0;
    }

    [[nodiscard]] auto count_matching_moves(
        const MoveDescription& description, const Position& position,
        const moves::MoveList& legalMoves)
        -> std::size_t
    {
        return static_cast<std::size_t>(
            std::ranges::count_if(legalMoves, [&description, &position](const Move move) {
                return describes(description, position, move);
            }));
    }

} // namespace

namespace {

    [[nodiscard]] auto get_check_string(
        const Position& position, const Move move)
        -> string_view
    {
        const auto newPos = after_move(position, move);

        if (not newPos.is_check())
            return { };

        if (not moves::any_legal_moves(newPos))
            return "#"; // checkmate

        return "ch"; // check
    }

    [[nodiscard]] auto format_piece_type(
        const PieceType type, const Color color, const bool utf8) -> string
    {
        if (utf8)
            return string { pieces::utf8::get(type, color) };

        return std::format("{}", type);
    }

    // Returns the qualifier used to tell apart pieces of the same type, & the set of
    // files that it describes. Pawns are qualified by their file, & rooks, knights &
    // bishops by the side of the board they're on.
    [[nodiscard]] auto get_piece_qualifier(
        const PieceType type, const File file)
        -> std::optional<std::pair<string_view, FileMask>>
    {
        switch (type) {
            case PieceType::Pawn:
                return std::pair { FILE_NAMES.at(std::to_underlying(file)), file_mask(file) };

            case PieceType::Knight: [[fallthrough]];
            case PieceType::Bishop: [[fallthrough]];
            case PieceType::Rook  : {
                const bool kingside = (file_mask(file) & KINGSIDE_FILES) != 0;

                return std::pair {
                    kingside ? string_view { "K" } : string_view { "Q" },
                    kingside ? KINGSIDE_FILES : QUEENSIDE_FILES
                };
            }

            case PieceType::Queen: [[fallthrough]];
            case PieceType::King : [[fallthrough]];
            default:
                return std::nullopt;
        }
    }

} // namespace

auto to_descriptive(
    const Position& position, const Move move, const bool printPieceTypeAsUTF8) -> string
{
    assert(not move.is_null());

    const auto checkStr = get_check_string(position, move);

    if (position.is_castling(move)) {
        static constexpr string_view KINGSIDE_CASTLE { "O-O" };
        static constexpr string_view QUEENSIDE_CASTLE { "O-O-O" };

        return std::format(
            "{}{}",
            (position.castling_squares(move).kingTo.file == board::File::G) ? KINGSIDE_CASTLE : QUEENSIDE_CASTLE,
            checkStr);
    }

    const auto color = position.sideToMove;

    const auto pieceStr = format_piece_type(move.piece(), color, printPieceTypeAsUTF8);

    const auto promotionStr = move.promoted_type()
                                  .transform([color, printPieceTypeAsUTF8](const PieceType type) {
                                      return std::format("={}", format_piece_type(type, color, printPieceTypeAsUTF8));
                                  })
                                  .value_or(string { });

    const auto toSquare   = square_name(move.to(), color);
    const auto fromSquare = std::format("({})", square_name(move.from(), color));

    const auto qualifier = get_piece_qualifier(move.piece(), move.from().file);

    const bool isCapture = position.is_capture(move);

    const auto legalMoves = moves::generate(position);

    // returns true if the given description refers only to the move being printed
    auto is_unique = [&position, &legalMoves](const MoveDescription& description) {
        return std::cmp_equal(count_matching_moves(description, position, legalMoves), 1);
    };

    if (not isCapture) {
        MoveDescription description {
            .piece        = move.piece(),
            .from         = { },
            .captured     = std::nullopt,
            .to           = SquareFilter::exactly(move.to()),
            .promotedType = move.promoted_type()
        };

        auto format_quiet = [&](const string_view qual, const string_view from) {
            return std::format("{}{}{}-{}{}{}",
                qual, pieceStr, from, toSquare, promotionStr, checkStr);
        };

        // P-K4
        if (is_unique(description))
            return format_quiet({ }, { });

        // KR-Q1
        if (qualifier.has_value()) {
            description.from.files = qualifier->second;

            if (is_unique(description))
                return format_quiet(qualifier->first, { });
        }

        // R(QR1)-Q1
        return format_quiet({ }, fromSquare);
    }

    const auto capturedType = get_captured_type(position, move);

    const auto capturedStr = format_piece_type(
        capturedType,
        color == Color::White ? Color::Black : Color::White,
        printPieceTypeAsUTF8);

    MoveDescription description {
        .piece        = move.piece(),
        .from         = { },
        .captured     = PieceFilter { .type = capturedType },
        .to           = { },
        .promotedType = move.promoted_type()
    };

    auto format_capture = [&](const string_view qual, const string_view from, const bool withTarget) {
        return std::format("{}{}{}x{}{}{}{}",
            qual, pieceStr, from, capturedStr,
            withTarget ? std::format("({})", toSquare) : string { },
            promotionStr, checkStr);
    };

    // PxP
    if (is_unique(description))
        return format_capture({ }, { }, false);

    // QBPxP
    if (qualifier.has_value()) {
        auto qualified = description;

        qualified.from.files = qualifier->second;

        if (is_unique(qualified))
            return format_capture(qualifier->first, { }, false);
    }

    // PxP(Q4)
    description.to = SquareFilter::exactly(move.to());

    if (is_unique(description))
        return format_capture({ }, { }, true);

    // QBPxP(Q5)
    if (qualifier.has_value()) {
        description.from.files = qualifier->second;

        if (is_unique(description))
            return format_capture(qualifier->first, { }, true);
    }

    // N(KB3)xP(Q4)
    return format_capture({ }, fromSquare, true);
}

namespace {

    using MoveOrError = std::expected<Move, string>;

    // Parses a file name, either complete ("QB", "K") or without the side
    // of the board ("B", meaning either QB or KB)
    [[nodiscard]] auto parse_file_name(string_view text) -> std::optional<FileMask>
    {
        if (text == "K")
            return file_mask(File::E);

        if (text == "Q")
            return file_mask(File::D);

        FileMask wing { ALL_FILES };

        if (text.length() == 2uz) {
            if (text.front() == 'K')
                wing = KINGSIDE_FILES;
            else if (text.front() == 'Q')
                wing = QUEENSIDE_FILES;
            else
                return std::nullopt;

            text.remove_prefix(1uz);
        }

        if (text.length() != 1uz)
            return std::nullopt;

        switch (text.front()) {
            case 'R': return static_cast<FileMask>((file_mask(File::A) | file_mask(File::H)) & wing);
            case 'N': return static_cast<FileMask>((file_mask(File::B) | file_mask(File::G)) & wing);
            case 'B': return static_cast<FileMask>((file_mask(File::C) | file_mask(File::F)) & wing);
            default : return std::nullopt;
        }
    }

    // Parses a square name, such as "KB3" or "B3"
    [[nodiscard]] auto parse_square(
        const string_view text, const Color color)
        -> std::optional<SquareFilter>
    {
        if (text.length() < 2uz)
            return std::nullopt;

        const auto rankChar = text.back();

        if (rankChar < '1' or rankChar > '8')
            return std::nullopt;

        const auto number = rankChar - '0';

        const auto rank = static_cast<Rank>(
            color == Color::White ? number - 1 : 8 - number);

        return parse_file_name(text.substr(0uz, text.length() - 1uz))
            .transform([rank](const FileMask files) {
                return SquareFilter { .files = files, .rank = rank };
            });
    }

    // Parses a piece, optionally qualified by a file (for pawns) or side of the board,
    // such as "N", "QBP" or "KR"
    [[nodiscard]] auto parse_piece(string_view text) -> std::optional<PieceFilter>
    {
        if (text.empty())
            return std::nullopt;

        if (text.back() == 'P') {
            text.remove_suffix(1uz);

            if (text.empty())
                return PieceFilter { .type = PieceType::Pawn };

            return parse_file_name(text)
                .transform([](const FileMask files) {
                    return PieceFilter { .type = PieceType::Pawn, .files = files };
                });
        }

        if (text.length() == 1uz) {
            return pieces::from_string(text)
                .transform([](const PieceType type) -> std::optional<PieceFilter> {
                    return PieceFilter { .type = type };
                })
                .value_or(std::nullopt);
        }

        if (text.length() != 2uz)
            return std::nullopt;

        const auto wing = text.front();

        if (wing != 'K' and wing != 'Q')
            return std::nullopt;

        const auto type = pieces::from_string(text.substr(1uz));

        if (not type.has_value() or *type == PieceType::King or *type == PieceType::Queen)
            return std::nullopt;

        return PieceFilter {
            .type  = *type,
            .files = wing == 'K' ? KINGSIDE_FILES : QUEENSIDE_FILES
        };
    }

    // If text ends with a parenthesized group, removes it from text & returns its contents
    [[nodiscard]] auto pop_parenthesized_suffix(string_view& text) -> std::optional<string_view>
    {
        if (not text.ends_with(')'))
            return std::nullopt;

        const auto openParen = text.rfind('(');

        if (openParen == string_view::npos)
            return std::nullopt;

        const auto contents = text.substr(openParen + 1uz, text.length() - openParen - 2uz);

        text = text.substr(0uz, openParen);

        return contents;
    }

    // Removes check, mate & en passant suffixes, which don't affect the move
    void remove_suffixes(string_view& text)
    {
        static constexpr std::array<string_view, 6uz> suffixes {
            "MATE", "CH", "E.P.", "EP", "+", "#"
        };

        bool removedAny { true };

        while (removedAny) {
            removedAny = false;

            for (const auto suffix : suffixes) {
                if (text.ends_with(suffix)) {
                    text.remove_suffix(suffix.length());
                    text       = util::strings::trim(text);
                    removedAny = true;
                }
            }
        }
    }

    [[nodiscard]] auto parse_description(
        const Position& position, string_view text)
        -> std::expected<MoveDescription, string>
    {
        const auto color = position.sideToMove;

        auto invalid = [text](const string_view part) {
            return std::unexpected {
                std::format("Invalid {} in descriptive move: {}", part, text)
            };
        };

        const auto separator = text.find_first_of("-X");

        if (separator == string_view::npos)
            return invalid("format (no '-' or 'x')");

        auto pieceText = text.substr(0uz, separator);
        auto rest      = text.substr(separator + 1uz);

        const bool isCapture = text.at(separator) == 'X';

        MoveDescription description;

        // starting square, as in R(QR1)-Q1
        if (const auto fromText = pop_parenthesized_suffix(pieceText)) {
            const auto fromSquare = parse_square(*fromText, color);

            if (not fromSquare.has_value())
                return invalid("starting square");

            description.from = *fromSquare;
        }

        const auto piece = parse_piece(pieceText);

        if (not piece.has_value())
            return invalid("piece");

        description.piece = piece->type;
        description.from.files &= piece->files;

        // promotion, as in P-K8=Q or P-K8(Q)
        if (const auto eqSgn = rest.find('='); eqSgn != string_view::npos) {
            const auto promotedText = rest.substr(eqSgn + 1uz);

            if (promotedText.length() != 1uz)
                return invalid("promoted piece type");

            const auto promotedType = pieces::from_string(promotedText);

            if (not promotedType.has_value())
                return invalid("promoted piece type");

            description.promotedType = *promotedType;

            rest = rest.substr(0uz, eqSgn);
        } else {
            auto withoutParens = rest;

            if (const auto parenText = pop_parenthesized_suffix(withoutParens);
                parenText.has_value() and parenText->length() == 1uz) {
                const auto promotedType = pieces::from_string(*parenText);

                if (not promotedType.has_value())
                    return invalid("promoted piece type");

                description.promotedType = *promotedType;

                rest = withoutParens;
            }
        }

        if (not isCapture) {
            const auto toSquare = parse_square(rest, color);

            if (not toSquare.has_value())
                return invalid("target square");

            description.to = *toSquare;

            return description;
        }

        // target square, as in PxP(Q4)
        if (const auto toText = pop_parenthesized_suffix(rest)) {
            const auto toSquare = parse_square(*toText, color);

            if (not toSquare.has_value())
                return invalid("target square");

            description.to = *toSquare;
        }

        description.captured = parse_piece(rest);

        if (not description.captured.has_value())
            return invalid("captured piece");

        return description;
    }

} // namespace

auto from_descriptive(
    const Position& position, const string_view text) -> MoveOrError
{
    const auto trimmed = util::strings::trim(text);

    if (trimmed.empty())
        return std::unexpected { "Cannot parse Move from empty string" };

    string upper { trimmed };

    std::ranges::transform(upper, upper.begin(), [](const char character) {
        return static_cast<char>(std::toupper(static_cast<unsigned char>(character)));
    });

    string_view moveText { upper };

    remove_suffixes(moveText);

    if (moveText.contains("O-O") or moveText.contains("0-0")) {
        if (moveText.contains("-O-") or moveText.contains("-0-"))
            return position.get_castling_move(false);

        return position.get_castling_move(true);
    }

    return parse_description(position, moveText)
        .and_then([&position, trimmed](const MoveDescription& description) -> MoveOrError {
            const auto legalMoves = moves::generate(position);

            const auto numMatches = count_matching_moves(description, position, legalMoves);

            if (numMatches == 0uz) {
                return std::unexpected {
                    std::format("No legal move matches descriptive move: {}", trimmed)
                };
            }

            if (numMatches > 1uz) {
                return std::unexpected {
                    std::format("Descriptive move {} is ambiguous: {} legal moves match",
                        trimmed, numMatches)
                };
            }

            return *std::ranges::find_if(legalMoves, [&description, &position](const Move move) {
                return describes(description, position, move);
            });
        });
}

} // namespace chess::notation
