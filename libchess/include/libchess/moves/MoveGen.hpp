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

/** @file
    This file provides move generation functions.
    @ingroup moves
 */

#pragma once

#include <algorithm>
#include <array>
#include <beman/inplace_vector/inplace_vector.hpp>
#include <cassert>
#include <cstdint> // IWYU pragma: keep - for UINT64_C
#include <iterator>
#include <libchess/board/Bitboard.hpp>
#include <libchess/board/Masks.hpp>
#include <libchess/board/Pieces.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/board/Shifts.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Magics.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/PseudoLegal.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <optional>
#include <ranges>
#include <utility>

namespace chess::moves {

using game::Position;
using PieceType = pieces::Type;

/// @ingroup moves
/// @{

/** A convenience typedef for a fixed-size inplace_vector of moves.

    @tparam N The maximum number of moves that can be stored in the list.

    @see MoveList
 */
template <size_t N>
using NMoveList = beman::inplace_vector::inplace_vector<Move, N>;

/** The maximum number of moves that can be generated for a position.
    The actual maximum number of legal moves for any known position
    is 218, for the position
    ``R6R/3Q4/1Q4Q1/4Q3/2Q4Q/Q4Q2/pp1Q4/kBNN1KB1 w - - 0 1``.

    @see MoveList
 */
inline constexpr auto MAX_MOVES = 256uz;

/** A stack-allocated array of moves.
    @see MAX_MOVES, NMoveList
 */
using MoveList = NMoveList<MAX_MOVES>;

/** Generates a list of all legal moves for the side to move in the given position.
    The list of moves is not sorted in any particular manner.

    @see generate_for()
 */
template <bool CapturesOnly = false>
void generate(
    const Position&                 position,
    std::output_iterator<Move> auto outputIt);

/** Generates a list of all legal moves for the side to move in the given position.
    If the side to move is in checkmate or stalemate, this returns an empty list.
    The list of moves is not sorted in any particular manner.

    @see generate_for()
 */
template <bool CapturesOnly = false>
[[nodiscard]] auto generate(const Position& position) -> MoveList;

/** Generates a list of all legal moves for only the given piece type in the given position.

    Generating King moves will include castling. Generating pawn moves will include all
    pushes, double pushes, captures, promotions, and en passant captures.

    @see generate()
 */
template <bool CapturesOnly = false>
void generate_for(
    const Position& position, PieceType piece,
    std::output_iterator<Move> auto outputIt);

/** Generates a list of all legal moves for only the given piece type in the given position.

    Generating King moves will include castling. Generating pawn moves will include all
    pushes, double pushes, captures, promotions, and en passant captures.

    @see generate()
 */
template <bool CapturesOnly = false>
[[nodiscard]] auto generate_for(
    const Position& position, PieceType piece) -> MoveList;

/** Returns true if the side to move has any legal moves in the given position. */
[[nodiscard]] auto any_legal_moves(const Position& position) -> bool;

/** Creates a list of *potentially* legal en passant target squares.
    The intended use case is for UIs such as board editors, where you need to present
    the user a set of possible EP target square choices based on the position of the
    pawns on the board.
 */
[[nodiscard, gnu::pure]] auto get_potentially_legal_en_passant_target_squares(
    const Position& position);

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

    using board::Bitboard;
    using board::Rank;
    using board::Square;
    using pieces::Color;

    using board::prev_pawn_rank;

    namespace stdv       = std::views;
    namespace rank_masks = board::masks::ranks;
    namespace shifts     = board::shifts;

    inline constexpr auto PROMOTION_MASK     = rank_masks::ONE | rank_masks::EIGHT;
    inline constexpr auto NOT_PROMOTION_MASK = PROMOTION_MASK.inverse();

    inline constexpr std::array possiblePromotedTypes {
        PieceType::Knight, PieceType::Bishop, PieceType::Rook, PieceType::Queen
    };

    template <Color Side>
    [[nodiscard, gnu::pure]] constexpr auto get_pawn_pushes(
        const Position& position, const Bitboard emptySquares)
    {
        using Pushes = beman::inplace_vector::inplace_vector<Move, 32uz>;

        const auto allPushes = pseudo_legal::pawn_pushes<Side>(
            position.pieces_for<Side>().pawns,
            emptySquares);

        auto nonPromotingPushes = (allPushes & NOT_PROMOTION_MASK).squares()
                                | stdv::transform([](const Square target) noexcept {
                                      return Move {
                                          Square {
                                              .file = target.file,
                                              .rank = prev_pawn_rank<Side>(target.rank) },
                                          target, PieceType::Pawn
                                      };
                                  })
                                | std::ranges::to<Pushes>();

        auto promotingPushes = possiblePromotedTypes
                             | stdv::transform([pushes = (allPushes & PROMOTION_MASK).squares()](
                                                   const PieceType promotedType) noexcept {
                                   return pushes
                                        | stdv::transform([promotedType](const Square target) noexcept {
                                              return Move {
                                                  Square {
                                                      .file = target.file,
                                                      .rank = prev_pawn_rank<Side>(target.rank) },
                                                  target, PieceType::Pawn, promotedType
                                              };
                                          });
                               })
                             | stdv::join
                             | std::ranges::to<Pushes>();

        std::array moveLists {
            std::move(nonPromotingPushes), std::move(promotingPushes)
        };

        return stdv::join(std::move(moveLists))
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    template <Color Side>
    [[nodiscard, gnu::pure]] constexpr auto get_pawn_double_pushes(
        const Position& position, const Bitboard allOccupied)
    {
        static constexpr auto pawnStartingRank = Side == Color::White ? Rank::Two : Rank::Seven;

        const auto pushes = pseudo_legal::pawn_double_pushes<Side>(
            position.pieces_for<Side>().pawns,
            allOccupied);

        return pushes.squares()
             | stdv::transform([](const Square target) noexcept {
                   return Move {
                       Square {
                           .file = target.file,
                           .rank = pawnStartingRank },
                       target, PieceType::Pawn
                   };
               })
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    [[nodiscard, gnu::const]] constexpr auto get_pawn_captures_internal(
        const Bitboard                 startingBoard,
        const Bitboard                 targetBoard,
        const std::optional<PieceType> promotedType = std::nullopt)
    {
        return stdv::zip(
                   startingBoard.squares(), targetBoard.squares())
             | stdv::transform([promotedType](const auto& tuple) noexcept {
                   const auto [starting, target] = tuple;

                   return Move { starting, target, PieceType::Pawn, promotedType };
               });
    }

    template <Color Side>
    [[nodiscard, gnu::pure]] constexpr auto get_pawn_captures(
        const Position& position)
    {
        // We handle east & west captures separately to make set-wise operations easier.
        // This way, there is always a 1-1 relationship between a target square and a
        // starting square.

        const auto ourPawns    = position.pieces_for<Side>().pawns;
        const auto enemyPieces = position.pieces_for<pieces::other_side<Side>()>().occupied;

        const auto eastCaptures = shifts::pawn_capture_east<Side>(ourPawns) & enemyPieces;
        const auto westCaptures = shifts::pawn_capture_west<Side>(ourPawns) & enemyPieces;

        const auto eastPromotionCaptures = eastCaptures & PROMOTION_MASK;
        const auto westPromotionCaptures = westCaptures & PROMOTION_MASK;

        const auto eastRegCaptures = eastCaptures & NOT_PROMOTION_MASK;
        const auto westRegCaptures = westCaptures & NOT_PROMOTION_MASK;

        // starting positions of pawns that can make captures
        const auto canCapturePromoteEast = shifts::pawn_inv_capture_east<Side>(eastPromotionCaptures);
        const auto canCapturePromoteWest = shifts::pawn_inv_capture_west<Side>(westPromotionCaptures);

        const auto canRegCaptureEast = shifts::pawn_inv_capture_east<Side>(eastRegCaptures);
        const auto canRegCaptureWest = shifts::pawn_inv_capture_west<Side>(westRegCaptures);

        // max number of possible pawn captures is 16 * 4 possible promoted types
        using PawnCaptures = beman::inplace_vector::inplace_vector<Move, 64uz>;

        auto get_non_promoting_captures = [](const Bitboard startingBoard, const Bitboard targetBoard) {
            return get_pawn_captures_internal(startingBoard, targetBoard)
                 | std::ranges::to<PawnCaptures>();
        };

        auto get_promotion_captures = [](const Bitboard startingBoard, const Bitboard targetBoard) {
            return possiblePromotedTypes
                 | stdv::transform([startingBoard, targetBoard](const PieceType type) {
                       return get_pawn_captures_internal(startingBoard, targetBoard, type);
                   })
                 | stdv::join
                 | std::ranges::to<PawnCaptures>();
        };

        std::array moveLists {
            get_non_promoting_captures(canRegCaptureEast, eastRegCaptures),
            get_non_promoting_captures(canRegCaptureWest, westRegCaptures),
            get_promotion_captures(canCapturePromoteEast, eastPromotionCaptures),
            get_promotion_captures(canCapturePromoteWest, westPromotionCaptures)
        };

        return stdv::join(std::move(moveLists))
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    template <Color Side>
    [[nodiscard, gnu::pure]] constexpr auto get_en_passant(
        const Position& position) -> NMoveList<2uz>
    {
        // at most 2 captures are possible at a time
        using EPMoves = NMoveList<2uz>;

        return position.enPassantTargetSquare
            .transform([&position](const Square targetSquare) {
                const auto targetSquareBoard = Bitboard::from_square(targetSquare);

                const auto startSquares = shifts::pawn_inv_capture_east<Side>(targetSquareBoard)
                                        | shifts::pawn_inv_capture_west<Side>(targetSquareBoard);

                return (position.pieces_for<Side>().pawns & startSquares).squares()
                     | stdv::transform([targetSquare](const Square square) noexcept {
                           return Move {
                               square, targetSquare, PieceType::Pawn
                           };
                       })
                     | stdv::filter([&position](const Move move) {
                           return position.is_legal(move);
                       })
                     | std::ranges::to<EPMoves>();
            })
            .value_or(EPMoves { });
    }

    template <Color Side, bool CapturesOnly>
    constexpr void add_all_pawn_moves(
        const Position& position, const Bitboard allOccupied,
        std::output_iterator<Move> auto outputIt)
    {
        if constexpr (not CapturesOnly) {
            std::ranges::copy(
                get_pawn_pushes<Side>(position, allOccupied.inverse()),
                outputIt);

            std::ranges::copy(
                get_pawn_double_pushes<Side>(position, allOccupied),
                outputIt);
        }

        std::ranges::copy(
            get_pawn_captures<Side>(position),
            outputIt);

        std::ranges::copy(
            get_en_passant<Side>(position),
            outputIt);
    }

    template <Color Side, bool CapturesOnly>
    [[nodiscard, gnu::pure]] constexpr auto get_knight_moves(
        const Position& position)
    {
        const auto& ourPieces = position.pieces_for<Side>();

        return ourPieces.knights.subboards()
             | stdv::transform([ourOccupied      = ourPieces.occupied,
                                   theirOccupied = position.pieces_for<pieces::other_side<Side>()>().occupied](
                                   const Bitboard knightPos) noexcept {
                   auto knightMoves = pseudo_legal::knight(knightPos, ourOccupied);

                   if constexpr (CapturesOnly) {
                       knightMoves &= theirOccupied;
                   }

                   return knightMoves.squares()
                        | stdv::transform([knightPos](const Square targetSquare) noexcept {
                              return Move {
                                  Square::from_index(knightPos.first()),
                                  targetSquare, PieceType::Knight
                              };
                          });
               })
             | stdv::join
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    template <Color Side, bool CapturesOnly>
    [[nodiscard, gnu::pure]] auto get_bishop_moves(
        const Position& position,
        const Bitboard  occupiedSquares)
    {
        const auto& ourPieces = position.pieces_for<Side>();

        return ourPieces.bishops.squares()
             | stdv::transform([occupiedSquares,
                                   ourOccupied   = ourPieces.occupied,
                                   theirOccupied = position.pieces_for<pieces::other_side<Side>()>().occupied](
                                   const Square bishopPos) noexcept {
                   auto bishopMoves = magics::bishop(bishopPos, occupiedSquares, ourOccupied);

                   if constexpr (CapturesOnly) {
                       bishopMoves &= theirOccupied;
                   }

                   return bishopMoves.squares()
                        | stdv::transform([bishopPos](const Square targetSquare) noexcept {
                              return Move {
                                  bishopPos, targetSquare, PieceType::Bishop
                              };
                          });
               })
             | stdv::join
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    template <Color Side, bool CapturesOnly>
    [[nodiscard, gnu::pure]] auto get_rook_moves(
        const Position& position,
        const Bitboard  occupiedSquares)
    {
        const auto& ourPieces = position.pieces_for<Side>();

        return ourPieces.rooks.squares()
             | stdv::transform([occupiedSquares,
                                   ourOccupied   = ourPieces.occupied,
                                   theirOccupied = position.pieces_for<pieces::other_side<Side>()>().occupied](
                                   const Square rookPos) noexcept {
                   auto rookMoves = magics::rook(rookPos, occupiedSquares, ourOccupied);

                   if constexpr (CapturesOnly) {
                       rookMoves &= theirOccupied;
                   }

                   return rookMoves.squares()
                        | stdv::transform([rookPos](const Square targetSquare) noexcept {
                              return Move {
                                  rookPos, targetSquare, PieceType::Rook
                              };
                          });
               })
             | stdv::join
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    template <Color Side, bool CapturesOnly>
    [[nodiscard, gnu::pure]] auto get_queen_moves(
        const Position& position,
        const Bitboard  occupiedSquares)
    {
        const auto& ourPieces = position.pieces_for<Side>();

        return ourPieces.queens.squares()
             | stdv::transform([occupiedSquares,
                                   ourOccupied   = ourPieces.occupied,
                                   theirOccupied = position.pieces_for<pieces::other_side<Side>()>().occupied](
                                   const Square queenPos) noexcept {
                   auto queenMoves = magics::queen(queenPos, occupiedSquares, ourOccupied);

                   if constexpr (CapturesOnly) {
                       queenMoves &= theirOccupied;
                   }

                   return queenMoves.squares()
                        | stdv::transform([queenPos](const Square targetSquare) noexcept {
                              return Move {
                                  queenPos, targetSquare, PieceType::Queen
                              };
                          });
               })
             | stdv::join
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    template <Color Side, bool CapturesOnly>
    [[nodiscard, gnu::pure]] constexpr auto get_king_moves(
        const Position& position)
    {
        const auto& ourPieces = position.pieces_for<Side>();

        auto kingMoves = pseudo_legal::king(ourPieces.king, ourPieces.occupied);

        if constexpr (CapturesOnly) {
            kingMoves &= position.pieces_for<pieces::other_side<Side>()>().occupied;
        }

        return kingMoves.squares()
             | stdv::transform([kingSquare = ourPieces.get_king_location()](
                                   const Square targetSquare) noexcept {
                   return Move {
                       kingSquare, targetSquare, PieceType::King
                   };
               })
             | stdv::filter([&position](const Move move) {
                   return position.is_legal(move);
               });
    }

    // returns the squares on the same rank from first to last, including both of them
    [[nodiscard, gnu::const]] constexpr auto rank_segment(
        const Square first, const Square last) noexcept -> Bitboard
    {
        assert(first.rank == last.rank);

        const auto firstIdx = static_cast<size_t>(first.index());
        const auto lastIdx  = static_cast<size_t>(last.index());

        const auto low  = std::min(firstIdx, lastIdx);
        const auto high = std::max(firstIdx, lastIdx);

        static constexpr auto ALL_BITS = ~UINT64_C(0);

        return Bitboard {
            (ALL_BITS << low) & (ALL_BITS >> (63uz - high))
        };
    }

    // the squares that must be empty for castling, & the squares that the king passes through or
    // lands on, which must not be attacked
    struct CastlingMasks final {
        Bitboard mustBeEmpty;
        Bitboard kingPath;
    };

    [[nodiscard, gnu::const]] constexpr auto castling_masks(
        const Square kingSquare, const Square rookSquare,
        const Square kingDest, const Square rookDest) noexcept -> CastlingMasks
    {
        const auto kingBoard = Bitboard::from_square(kingSquare);

        const auto kingPath = rank_segment(kingSquare, kingDest);

        const auto mustBeEmpty = (kingPath | rank_segment(rookSquare, rookDest))
                               & (kingBoard | Bitboard::from_square(rookSquare)).inverse();

        // we already know that the king isn't in check, so its starting square isn't tested
        return { .mustBeEmpty = mustBeEmpty, .kingPath = kingPath & kingBoard.inverse() };
    }

    // This works for both standard chess & Chess960: the king & rook may start on any files
    // (as long as the king is between the rooks). The king always lands on the G or C file &
    // the rook on the F or D file. Every square the king or rook passes through or lands on
    // must be empty (except for the king & rook themselves), & the king may not pass through
    // or land on an attacked square.
    template <Color Side, bool Kingside>
    [[nodiscard, gnu::pure]] constexpr auto get_castling_move(
        const Position& position, const Bitboard allOccupied)
        -> std::optional<Move>
    {
        const auto rights = position.castling_rights_for<Side>();

        if constexpr (Kingside) {
            if (not rights.kingside)
                return std::nullopt;
        } else {
            if (not rights.queenside)
                return std::nullopt;
        }

        static constexpr auto OppositeColor = pieces::other_side<Side>();

        static constexpr auto rank = board::back_rank_for(Side);

        static constexpr Square kingDest { .file = Kingside ? File::G : File::C, .rank = rank };
        static constexpr Square rookDest { .file = Kingside ? File::F : File::D, .rank = rank };

        const auto& ourPieces   = position.pieces_for<Side>();
        const auto& theirPieces = position.pieces_for<OppositeColor>();

        // outside of Chess960, the king & rook are always on their standard squares, so the
        // masks & the move are worked out at compile time, since this runs in every move
        // generation while castling is available
        if (not position.chess960) {
            [[likely]];

            static constexpr Square standardKing { .file = File::E, .rank = rank };
            static constexpr Square standardRook { .file = Kingside ? File::H : File::A, .rank = rank };

            static constexpr auto standardMasks = castling_masks(standardKing, standardRook, kingDest, rookDest);

            assert(ourPieces.rooks.test(standardRook));

            if ((standardMasks.mustBeEmpty & allOccupied).any()
                or squares_attacked<OppositeColor>(theirPieces, standardMasks.kingPath, ourPieces.occupied)) {
                return std::nullopt;
            }

            if (const auto move = Kingside ? castle_kingside(Side) : castle_queenside(Side);
                position.is_legal(move)) {
                return move;
            }

            return std::nullopt;
        }

        const auto kingSquare = ourPieces.get_king_location();

        const Square rookSquare {
            .file = Kingside ? rights.kingsideRookFile : rights.queensideRookFile,
            .rank = rank
        };

        // these can only fail if the position was set up with invalid castling rights
        if (kingSquare.rank != rank or not ourPieces.rooks.test(rookSquare)) {
            [[unlikely]];
            return std::nullopt;
        }

        const auto [mustBeEmpty, kingPath] = castling_masks(kingSquare, rookSquare, kingDest, rookDest);

        if ((mustBeEmpty & allOccupied).any()
            or squares_attacked<OppositeColor>(theirPieces, kingPath, ourPieces.occupied)) {
            return std::nullopt;
        }

        // the final legality check catches the case where the castling rook was shielding
        // the king's destination square from an attack along the back rank
        // Chess960 castling is encoded as the king capturing its own rook
        if (const Move move { kingSquare, rookSquare, PieceType::King };
            position.is_legal(move)) {
            return move;
        }

        return std::nullopt;
    }

    template <Color Side>
    [[nodiscard, gnu::pure]] constexpr auto get_castling(
        const Position& position, const Bitboard allOccupied) -> NMoveList<2uz>
    {
        // castling out of check is not allowed
        if (position.is_check())
            return { };

        NMoveList<2uz> moves;

        auto add_move = [&moves](const Move move) {
            moves.emplace_back(move);
            return std::monostate { };
        };

        get_castling_move<Side, true>(position, allOccupied).transform(add_move);
        get_castling_move<Side, false>(position, allOccupied).transform(add_move);

        return moves;
    }

    template <Color Side, bool CapturesOnly>
    void generate_internal(
        const Position&                 position,
        std::output_iterator<Move> auto outputIt)
    {
        const auto& ourPieces   = position.pieces_for<Side>();
        const auto& theirPieces = position.pieces_for<pieces::other_side<Side>()>();

        const auto allOccupied = ourPieces.occupied | theirPieces.occupied;

        add_all_pawn_moves<Side, CapturesOnly>(position, allOccupied, outputIt);

        std::ranges::copy(
            get_knight_moves<Side, CapturesOnly>(position),
            outputIt);

        std::ranges::copy(
            get_bishop_moves<Side, CapturesOnly>(position, allOccupied),
            outputIt);

        std::ranges::copy(
            get_rook_moves<Side, CapturesOnly>(position, allOccupied),
            outputIt);

        std::ranges::copy(
            get_queen_moves<Side, CapturesOnly>(position, allOccupied),
            outputIt);

        std::ranges::copy(
            get_king_moves<Side, CapturesOnly>(position),
            outputIt);

        if constexpr (not CapturesOnly) {
            std::ranges::copy(
                get_castling<Side>(position, allOccupied),
                outputIt);
        }
    }

    template <Color Side, bool CapturesOnly>
    void generate_for_internal(
        const Position& position, const PieceType piece,
        std::output_iterator<Move> auto outputIt)
    {
        const auto& ourPieces   = position.pieces_for<Side>();
        const auto& theirPieces = position.pieces_for<pieces::other_side<Side>()>();

        const auto allOccupied = ourPieces.occupied | theirPieces.occupied;

        switch (piece) {
            case PieceType::Pawn: {
                add_all_pawn_moves<Side, CapturesOnly>(position, allOccupied, outputIt);
                return;
            }

            case PieceType::Knight: {
                std::ranges::copy(
                    get_knight_moves<Side, CapturesOnly>(position),
                    outputIt);
                return;
            }

            case PieceType::Bishop: {
                std::ranges::copy(
                    get_bishop_moves<Side, CapturesOnly>(position, allOccupied),
                    outputIt);
                return;
            }

            case PieceType::Rook: {
                std::ranges::copy(
                    get_rook_moves<Side, CapturesOnly>(position, allOccupied),
                    outputIt);
                return;
            }

            case PieceType::Queen: {
                std::ranges::copy(
                    get_queen_moves<Side, CapturesOnly>(position, allOccupied),
                    outputIt);
                return;
            }

            default             : [[fallthrough]];
            case PieceType::King: {
                std::ranges::copy(
                    get_king_moves<Side, CapturesOnly>(position),
                    outputIt);

                if constexpr (not CapturesOnly) {
                    // castling is considered a King move
                    std::ranges::copy(
                        get_castling<Side>(position, allOccupied),
                        outputIt);
                }

                return;
            }
        }
    }

    template <Color Side>
    [[nodiscard]] auto any_legal_moves_internal(const Position& position) -> bool
    {
        MoveList moves;

        // as an optimization, check for king moves first, because in a double check,
        // a king move would be the only valid response
        for (const auto piece : { PieceType::King, PieceType::Pawn, PieceType::Knight, PieceType::Queen, PieceType::Rook, PieceType::Bishop }) {
            generate_for_internal<Side, false>(position, piece, std::back_inserter(moves));

            if (not moves.empty())
                return true;

            moves.clear();
        }

        return false;
    }

} // namespace detail
#endif // DOXYGEN

template <bool CapturesOnly>
void generate(
    const Position&                 position,
    std::output_iterator<Move> auto outputIt)
{
    if (position.is_white_to_move())
        detail::generate_internal<Color::White, CapturesOnly>(position, outputIt);
    else
        detail::generate_internal<Color::Black, CapturesOnly>(position, outputIt);
}

template <bool CapturesOnly>
auto generate(const Position& position) -> MoveList
{
    MoveList moves;

    generate<CapturesOnly>(position, std::back_inserter(moves));

    return moves;
}

template <bool CapturesOnly>
void generate_for(
    const Position& position, const PieceType piece,
    std::output_iterator<Move> auto outputIt)
{
    if (position.is_white_to_move())
        detail::generate_for_internal<Color::White, CapturesOnly>(position, piece, outputIt);
    else
        detail::generate_for_internal<Color::Black, CapturesOnly>(position, piece, outputIt);
}

template <bool CapturesOnly>
auto generate_for(
    const Position& position, const PieceType piece)
    -> MoveList
{
    MoveList moves;

    generate_for<CapturesOnly>(position, piece, std::back_inserter(moves));

    return moves;
}

inline auto any_legal_moves(const Position& position) -> bool
{
    if (position.is_white_to_move())
        return detail::any_legal_moves_internal<Color::White>(position);

    return detail::any_legal_moves_internal<Color::Black>(position);
}

namespace detail {
    template <Color Side>
    [[nodiscard, gnu::pure]] auto potentially_legal_ep_squares(
        const Position& position) noexcept
    {
        using beman::inplace_vector::inplace_vector;

        static constexpr auto OppositeColor = pieces::other_side<Side>();

        static constexpr auto epRankMask = Side == Color::White
                                             ? board::masks::ranks::FIVE
                                             : board::masks::ranks::FOUR;

        const auto& ourPieces   = position.pieces_for<Side>();
        const auto& theirPieces = position.pieces_for<OppositeColor>();

        const auto possibleTakers = ourPieces.pawns & epRankMask;
        const auto posibleTaken   = theirPieces.pawns & epRankMask;

        return possibleTakers.subboards()
             | stdv::transform([posibleTaken](const Bitboard startSquare) noexcept {
                   const auto attacks   = patterns::pawn_attacks<Side>(startSquare);
                   const auto takenMask = patterns::pawn_pushes<Side>(posibleTaken);

                   return (attacks & takenMask).squares()
                        | std::ranges::to<inplace_vector<Square, 2uz>>();
               })
             | stdv::join
             | std::ranges::to<inplace_vector<Square, 8uz>>();
    }
} // namespace detail

inline auto get_potentially_legal_en_passant_target_squares(
    const Position& position)
{
    auto squares = position.is_white_to_move()
                     ? detail::potentially_legal_ep_squares<Color::White>(position)
                     : detail::potentially_legal_ep_squares<Color::Black>(position);

    // sort & filter duplicates

    std::ranges::sort(squares);

    const auto toErase = std::ranges::unique(squares);

    squares.erase(toErase.begin(), toErase.end());

    return squares;
}

} // namespace chess::moves
