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

/** @defgroup moves Moves
    Classes for modeling moves.
    In the search tree, positions are nodes and moves are edges between them.

    @ingroup libchess
 */

/** @file
    This file defines the Move struct.
    @ingroup moves
 */

#pragma once

#include <array>
#include <cassert>
#include <compare>
#include <cstddef> // IWYU pragma: keep - for size_t
#include <cstdint> // IWYU pragma: keep - for std::uint32_t
#include <libchess/board/Distances.hpp>
#include <libchess/board/File.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <optional>
#include <utility>

/** This namespace contains classes for modeling moves.
    @ingroup moves
 */
namespace chess::moves {

using std::size_t;

using board::File;
using board::Rank;
using board::Square;
using pieces::Color;

using PieceType      = pieces::Type;
using MaybePieceType = std::optional<PieceType>;

struct Move;

/** Creates a castling move, given the squares the king & castling rook start on.
    This works for both standard chess & Chess960. If the king is on the E file &
    the rook is on the A or H file, this returns the same move as ``castle_kingside()``
    or ``castle_queenside()``.

    @relates Move
    @ingroup moves
 */
[[nodiscard, gnu::const]] constexpr auto castling(Square kingSquare, Square rookSquare) noexcept -> Move;

/** This struct encodes information about a move.

    Moves are encoded as a starting and ending square, as well as a piece type.

    Castling is considered a king move. Castling with the king on the E file and the rook on
    the A or H file (the only kind of castling possible in standard chess) is encoded as the
    king's move, such as ``e1g1``. Any other castling move (which can only arise in Chess960)
    is encoded with a special flag, with the ``from`` square being the king's square and the
    ``to`` square being the castling rook's square (that is, "king takes rook"). Use
    ``castling_squares()`` to get the actual king & rook squares for any castling move.

    En passant cannot be identified solely using the information in this struct;
    based on the starting and ending squares of the capturing pawn, an en passant
    capture appears just like any other pawn capture.

    This struct also does not directly identify if the move is a capture.

    Null moves are supported; a null move essentially indicates swapping the side
    to move and incrementing the halfmove counter without changing any piece positions.

    @ingroup moves
    @todo Flags for en passant, maybe isCapture/isCheck, isCastling
 */
struct Move final {
    /** Creates a null move. */
    constexpr Move() = default;

    /** Creates a move. */
    constexpr Move(
        Square start, Square end,
        PieceType      type,
        MaybePieceType promotedType = std::nullopt);

    /** Returns the starting square of the moving piece.
        In the case of en passant, this is the square that the capturing pawn started on.
        In the case of castling, this is the square that the king started on.
     */
    [[nodiscard]] constexpr auto from() const noexcept -> Square;

    /** Returns the ending square of the moving piece.
        In the case of en passant, this is the square that the capturing pawn lands on.
        In the case of standard castling, this is the square that the king ends on. For
        Chess960 castling, this is the square that the castling rook starts on.

        @see castling_squares()
     */
    [[nodiscard]] constexpr auto to() const noexcept -> Square;

    /** Returns the type of the moving piece.
        For a promotion, this is pawn; for castling, this is king.
     */
    [[nodiscard]] constexpr auto piece() const noexcept -> PieceType;

    /** Returns the promoted-to type, or ``nullopt`` if this move is not a promotion. */
    [[nodiscard]] constexpr auto promoted_type() const noexcept -> MaybePieceType;

    /** Returns a hash code for this move. */
    [[nodiscard]] constexpr auto hash() const noexcept -> size_t;

    /** Returns true if this is a null move. */
    [[nodiscard]] auto is_null() const noexcept -> bool { return std::cmp_equal(data, 0); }

    /** Returns true if this move is a promotion. */
    [[nodiscard]] constexpr auto is_promotion() const noexcept -> bool;

    /** Returns true if this move is a promotion to a piece other than a queen. */
    [[nodiscard]] constexpr auto is_under_promotion() const noexcept -> bool;

    /** Returns true if this move is castling (in either direction). */
    [[nodiscard]] constexpr auto is_castling() const noexcept -> bool;

    /** Returns true if this move is a castling move that was encoded in Chess960 form
        (that is, as "king takes rook"). Standard castling moves (with the king on the E file
        and the rook on the A or H file) return false, even in a Chess960 game.
     */
    [[nodiscard]] constexpr auto is_chess960_castling() const noexcept -> bool;

    /** Returns true if this move is kingside castling. This is only meaningful if
        ``is_castling()`` returns true.
     */
    [[nodiscard]] constexpr auto is_kingside_castling() const noexcept -> bool;

    /** This struct describes the squares involved in a castling move. */
    struct CastlingSquares final {
        /** The square the king starts on. */
        Square kingFrom;

        /** The square the king lands on. This is always on the G or C file. */
        Square kingTo;

        /** The square the castling rook starts on. */
        Square rookFrom;

        /** The square the rook lands on. This is always on the F or D file. */
        Square rookTo;
    };

    /** Returns the squares the king & rook move between for a castling move.
        This function should only be called if ``is_castling()`` returns true.
     */
    [[nodiscard]] constexpr auto castling_squares() const noexcept -> CastlingSquares;

    constexpr auto operator==(const Move&) const noexcept -> bool = default;

private:
    friend constexpr auto castling(Square kingSquare, Square rookSquare) noexcept -> Move;

    using Integer = std::uint16_t;

    [[nodiscard]] constexpr auto get_flags() const noexcept -> Integer;

    // A move needs 16 bits to be stored
    // Square indices are 0-63, so we need 6 bits to store them
    //
    // bit  0- 5: destination square index
    // bit  6-11: origin square index
    // bit 12-15: integer (0-15) that encodes both moving type & promoted type
    //          : 0-5 gives moving piece type & implies the move is not a promotion
    //          : 6 is Chess960 castling (the moving type is king), since a promotion
    //          : to a pawn can't happen
    //          : 7-11 gives promoted piece type, implies the moving type is pawn
    //          : get_flags() declared above returns this integer
    //
    // Special case is a null move, this integer will be 0
    Integer data { UINT16_C(0) };
};

/** Provides a strong ordering of moves. This can be useful for sorting lists of moves.
    @ingroup moves
    @relates Move
 */
[[nodiscard, gnu::pure]] constexpr auto operator<=>(const Move& first, const Move& second) noexcept
    -> std::strong_ordering
{
    return first.hash() <=> second.hash();
}

/// @ingroup moves
/// @{

/** Creates a move encoding kingside ("short") castling for the given color.

    @see castle_queenside()
    @relates Move
 */
[[nodiscard, gnu::const]] constexpr auto castle_kingside(Color color) noexcept -> Move;

/** Creates a move encoding queenside ("long") castling for the given color.

    @see castle_kingside()
    @relates Move
 */
[[nodiscard, gnu::const]] constexpr auto castle_queenside(Color color) noexcept -> Move;

/** Creates a move encoding a pawn promotion.
    This function creates simple promotions that don't involve captures.

    @relates Move
 */
[[nodiscard, gnu::const]] constexpr auto promotion(
    File file, Color color, PieceType promotedType = PieceType::Queen) noexcept -> Move;

/// @}

/*
                         ___                           ,--,
      ,---,            ,--.'|_                ,--,   ,--.'|
    ,---.'|            |  | :,'             ,--.'|   |  | :
    |   | :            :  : ' :             |  |,    :  : '    .--.--.
    |   | |   ,---.  .;__,'  /    ,--.--.   `--'_    |  ' |   /  /    '
  ,--.__| |  /     \ |  |   |    /       \  ,' ,'|   '  | |  |  :  /`./
 /   ,'   | /    /  |:__,'| :   .--.  .-. | '  | |   |  | :  |  :  ;_
.   '  /  |.    ' / |  '  : |__  \__\/: . . |  | :   '  : |__ \  \    `.
'   ; |:  |'   ;   /|  |  | '.'| ," .--.; | '  : |__ |  | '.'| `----.   \
|   | '/  ''   |  / |  ;  :    ;/  /  ,.  | |  | '.'|;  :    ;/  /`--'  /__  ___  ___
|   :    :||   :    |  |  ,   /;  :   .'   \;  :    ;|  ,   /'--'.     /  .\/  .\/  .\
 \   \  /   \   \  /    ---`-' |  ,     .-./|  ,   /  ---`-'   `--'---'\  ; \  ; \  ; |
  `----'     `----'             `--`---'     ---`-'                     `--" `--" `--"

 */

#ifndef DOXYGEN
namespace detail {
    using Integer = std::uint16_t;

    inline constexpr auto LOWEST_SIX_BITS_MASK = 63uz;

    inline constexpr Integer START_SQUARE_OFFSET = UINT16_C(6);
    inline constexpr Integer FLAGS_OFFSET        = UINT16_C(12);

    inline constexpr auto PROMOTED_TYPE_OFFSET_WITHIN_FLAGS = 6uz;

    // flags value for Chess960 castling. This is the value a "promotion to pawn" would
    // have, so values greater than this are promotions
    inline constexpr auto CHESS960_CASTLING_FLAGS = PROMOTED_TYPE_OFFSET_WITHIN_FLAGS;

    [[nodiscard, gnu::const]] constexpr auto pack_fields(
        const Square start, const Square end, const PieceType type,
        const MaybePieceType promotedType) noexcept
        -> Integer
    {
        const auto flags = promotedType
                               .transform([](const PieceType prom) {
                                   return PROMOTED_TYPE_OFFSET_WITHIN_FLAGS + std::to_underlying(prom);
                               })
                               .value_or(std::to_underlying(type));

        return static_cast<Integer>(
            static_cast<Integer>(end.index())
            + (static_cast<Integer>(start.index()) << START_SQUARE_OFFSET)
            + (static_cast<Integer>(flags) << FLAGS_OFFSET));
    }
} // namespace detail
#endif

constexpr Move::Move(
    const Square start, const Square end,
    const PieceType      type,
    const MaybePieceType promotedType)
    : data { detail::pack_fields(start, end, type, promotedType) }
{
#ifndef NDEBUG
    if (promotedType.has_value()) {
        assert(type == PieceType::Pawn);
        assert(promotedType != PieceType::King);
        assert(promotedType != PieceType::Pawn);
    }
#endif
}

constexpr auto Move::get_flags() const noexcept -> Integer
{
    static constexpr auto LOWEST_FOUR_BITS_MASK = 15uz;

    return (data >> detail::FLAGS_OFFSET) & LOWEST_FOUR_BITS_MASK;
}

constexpr auto Move::from() const noexcept -> Square
{
    return Square::from_index((data >> detail::START_SQUARE_OFFSET) & detail::LOWEST_SIX_BITS_MASK);
}

constexpr auto Move::to() const noexcept -> Square
{
    return Square::from_index(data & detail::LOWEST_SIX_BITS_MASK);
}

constexpr auto Move::piece() const noexcept -> PieceType
{
    // flags 0-5 are the moving type, 6 is Chess960 castling (a king move), & anything
    // greater is a promotion (a pawn move). A lookup table is faster than branching here
    static constexpr std::array<PieceType, 16uz> PIECE_TYPES {
        PieceType::Pawn, PieceType::Knight, PieceType::Bishop, PieceType::Rook,
        PieceType::Queen, PieceType::King, PieceType::King, PieceType::Pawn,
        PieceType::Pawn, PieceType::Pawn, PieceType::Pawn, PieceType::Pawn,
        PieceType::Pawn, PieceType::Pawn, PieceType::Pawn, PieceType::Pawn
    };

    return PIECE_TYPES[get_flags()];
}

constexpr auto Move::promoted_type() const noexcept -> MaybePieceType
{
    const auto flags = get_flags();

    if (std::cmp_less_equal(flags, detail::CHESS960_CASTLING_FLAGS))
        return std::nullopt;

    return static_cast<PieceType>(flags - detail::PROMOTED_TYPE_OFFSET_WITHIN_FLAGS);
}

constexpr auto Move::is_promotion() const noexcept -> bool
{
    return std::cmp_greater(
        get_flags(), detail::CHESS960_CASTLING_FLAGS);
}

constexpr auto Move::is_under_promotion() const noexcept -> bool
{
    return promoted_type()
        .transform([](const PieceType type) { return type != PieceType::Queen; })
        .value_or(false);
}

constexpr auto Move::is_chess960_castling() const noexcept -> bool
{
    return std::cmp_equal(get_flags(), detail::CHESS960_CASTLING_FLAGS);
}

constexpr auto Move::is_castling() const noexcept -> bool
{
    const auto flags = get_flags();

    if (std::cmp_equal(flags, detail::CHESS960_CASTLING_FLAGS))
        return true;

    // a regular king move can only ever move 1 file
    return std::cmp_equal(flags, std::to_underlying(PieceType::King))
       and std::cmp_greater(
           file_distance(from(), to()),
           1uz);
}

constexpr auto Move::is_kingside_castling() const noexcept -> bool
{
    // for both encodings, the to square is on the kingside of the from square
    return std::to_underlying(to().file) > std::to_underlying(from().file);
}

constexpr auto Move::castling_squares() const noexcept -> CastlingSquares
{
    assert(is_castling());

    const auto kingFrom = from();

    const auto rank = kingFrom.rank;

    const bool isKingside = is_kingside_castling();

    const Square rookFrom = is_chess960_castling()
                              ? to()
                              : Square { .file = isKingside ? File::H : File::A, .rank = rank };

    return {
        .kingFrom = kingFrom,
        .kingTo   = Square { .file = isKingside ? File::G : File::C, .rank = rank },
        .rookFrom = rookFrom,
        .rookTo   = Square { .file = isKingside ? File::F : File::D, .rank = rank }
    };
}

constexpr auto Move::hash() const noexcept -> size_t
{
    // based on a congruential pseudo-random number generator
    return (static_cast<size_t>(data) * 6364136223846793005uz) + 1442695040888963407uz;
}

constexpr auto castle_kingside(const Color color) noexcept -> Move
{
    const auto rank = board::back_rank_for(color);

    return {
        Square { .file = File::E, .rank = rank },
        Square { .file = File::G, .rank = rank },
        PieceType::King
    };
}

constexpr auto castle_queenside(const Color color) noexcept -> Move
{
    const auto rank = board::back_rank_for(color);

    return {
        Square { .file = File::E, .rank = rank },
        Square { .file = File::C, .rank = rank },
        PieceType::King
    };
}

constexpr auto castling(
    const Square kingSquare, const Square rookSquare) noexcept
    -> Move
{
    assert(kingSquare.rank == rookSquare.rank);
    assert(kingSquare.file != rookSquare.file);

    if (kingSquare.file == File::E) {
        if (rookSquare.file == File::H)
            return castle_kingside(kingSquare.rank == Rank::One ? Color::White : Color::Black);

        if (rookSquare.file == File::A)
            return castle_queenside(kingSquare.rank == Rank::One ? Color::White : Color::Black);
    }

    Move move;

    move.data = static_cast<Move::Integer>(
        static_cast<Move::Integer>(rookSquare.index())
        + (static_cast<Move::Integer>(kingSquare.index()) << detail::START_SQUARE_OFFSET)
        + (static_cast<Move::Integer>(detail::CHESS960_CASTLING_FLAGS) << detail::FLAGS_OFFSET));

    return move;
}

constexpr auto promotion(
    const File file, const Color color, const PieceType promotedType) noexcept
    -> Move
{
    assert(promotedType != PieceType::King);
    assert(promotedType != PieceType::Pawn);

    const bool isWhite = color == Color::White;

    return {
        Square { .file = file, .rank = isWhite ? Rank::Seven : Rank::Two },
        Square { .file = file, .rank = isWhite ? Rank::Eight : Rank::One },
        PieceType::Pawn,
        promotedType
    };
}

} // namespace chess::moves
