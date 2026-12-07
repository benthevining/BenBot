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

#include "game/Zobrist.hpp"
#include <algorithm>
#include <array>
#include <cstdint> // IWYU pragma: keep - for std::uint_least8_t
#include <format>
#include <libchess/board/Bitboard.hpp>
#include <libchess/board/Distances.hpp>
#include <libchess/board/Masks.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/game/Result.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/MoveGen.hpp>
#include <libchess/pieces/Colors.hpp>
#include <libchess/pieces/PieceTypes.hpp>
#include <magic_enum/magic_enum.hpp>
#include <optional>
#include <string>
#include <utility>

namespace chess::game {

using board::Rank;
using std::size_t;
using std::uint_least8_t;

namespace {

    void update_bitboards(
        Position& position, const Move move) noexcept
    {
        auto& ourPieces      = position.our_pieces();
        auto& opponentPieces = position.their_pieces();

        opponentPieces.capture_at(move.to());

        ourPieces.our_move(move, position.sideToMove);

        if (position.is_en_passant(move)) {
            const auto idx = get_en_passant_captured_square(
                position.enPassantTargetSquare.value(),
                position.is_white_to_move())
                                 .index();

            opponentPieces.pawns.unset(idx);
            opponentPieces.occupied.unset(idx);
        }
    }

    [[nodiscard, gnu::const]] constexpr auto get_en_passant_target_square(
        const Move move, const bool isWhite) noexcept
        -> std::optional<Square>
    {
        if (move.piece() != PieceType::Pawn
            or std::cmp_not_equal(
                rank_distance(move.from(), move.to()),
                2)) {
            return std::nullopt;
        }

        return Square {
            .file = move.to().file,
            .rank = isWhite ? Rank::Three : Rank::Six
        };
    }

    [[nodiscard]] constexpr auto update_castling_rights(
        Position& pos, const bool isWhite, const Move& move) noexcept
        -> zobrist::CastlingRightsChanges
    {
        const auto whiteOldRights = pos.whiteCastlingRights;
        const auto blackOldRights = pos.blackCastlingRights;

        auto& ourRights   = isWhite ? pos.whiteCastlingRights : pos.blackCastlingRights;
        auto& theirRights = isWhite ? pos.blackCastlingRights : pos.whiteCastlingRights;

        if (pos.chess960) {
            [[unlikely]];

            if (isWhite) {
                ourRights.chess960_our_move<Color::White>(move);
                theirRights.chess960_their_move<Color::Black>(move);
            } else {
                ourRights.chess960_our_move<Color::Black>(move);
                theirRights.chess960_their_move<Color::White>(move);
            }
        } else {
            ourRights.our_move(move);

            if (isWhite)
                theirRights.their_move<Color::Black>(move);
            else
                theirRights.their_move<Color::White>(move);
        }

        const auto whiteNewRights = pos.whiteCastlingRights;
        const auto blackNewRights = pos.blackCastlingRights;

        return {
            .whiteKingside  = whiteOldRights.kingside != whiteNewRights.kingside,
            .whiteQueenside = whiteOldRights.queenside != whiteNewRights.queenside,
            .blackKingside  = blackOldRights.kingside != blackNewRights.kingside,
            .blackQueenside = blackOldRights.queenside != blackNewRights.queenside
        };
    }

} // namespace

void Position::make_move(const Move move)
{
    if (chess960) {
        [[unlikely]];

        if (is_chess960_castling(move)) {
            make_chess960_castling_move(move);
            return;
        }
    }

    const bool isCapture = is_capture(move);
    const bool isWhite   = is_white_to_move();

    const auto newEPSquare = get_en_passant_target_square(move, isWhite);

    const auto rightsChanges = update_castling_rights(*this, isWhite, move);

    hash = update(*this, move, newEPSquare, rightsChanges);

    pawnHash = zobrist::update_pawns(*this, move);

    update_bitboards(*this, move);

    if (isCapture or move.piece() == PieceType::Pawn) {
        // reset half-move counter (for 50-move draws & threefold repetition)
        halfmoveClock = UINT8_C(0);
        threefoldChecker.reset(hash);
    } else {
        ++halfmoveClock;
        threefoldChecker.push(hash);
    }

    enPassantTargetSquare = newEPSquare;

    // increment full move counter after every Black move
    if (not isWhite)
        ++fullMoveCounter;

    // flip side to move
    sideToMove = isWhite ? Color::Black : Color::White;
}

void Position::make_null_move()
{
    const bool isWhite = is_white_to_move();

    hash = zobrist::after_null_move(*this);

    ++halfmoveClock;

    // positions from before a null move can't be repeated in a real game, so they're forgotten
    // (Stockfish stops its repetition checks at the last null move, the same way)
    threefoldChecker.reset(hash);

    enPassantTargetSquare.reset();

    // increment full move counter after every Black move
    if (not isWhite)
        ++fullMoveCounter;

    // flip side to move
    sideToMove = isWhite ? Color::Black : Color::White;
}

namespace {
    using board::Square;

    [[nodiscard, gnu::const]] constexpr auto square_vertical_flip(
        const Square starting) noexcept -> Square
    {
        const auto board = board::Bitboard::from_square(starting);

        return Square::from_index(
            board::flips::vertical(board).first());
    }
} // namespace

void Position::flip()
{
    whitePieces = std::exchange(blackPieces, whitePieces);

    whitePieces.vertical_flip();
    blackPieces.vertical_flip();

    sideToMove = is_white_to_move() ? Color::Black : Color::White;

    whiteCastlingRights = std::exchange(blackCastlingRights, whiteCastlingRights);

    enPassantTargetSquare = enPassantTargetSquare.transform(square_vertical_flip);

    refresh_zobrist();
}

Position::Position()
{
    refresh_zobrist();
}

void Position::refresh_zobrist()
{
    hash     = zobrist::calculate(*this);
    pawnHash = zobrist::calculate_pawns(*this);

    threefoldChecker.reset(hash);
}

auto Position::is_checkmate() const -> bool
{
    return is_check()
       and not moves::any_legal_moves(*this);
}

auto Position::is_stalemate() const -> bool
{
    return not is_check()
       and not moves::any_legal_moves(*this);
}

auto Position::is_fifty_move_draw() const -> bool
{
    return std::cmp_greater_equal(halfmoveClock, 100)
       and moves::any_legal_moves(*this); // side to move must have at least 1 legal move
}

auto Position::is_draw_by_insufficient_material() const noexcept -> bool
{
    // even if either side has a single pawn that can't move, mate can still be possible
    if (whitePieces.pawns.any() or blackPieces.pawns.any()
        or whitePieces.rooks.any() or blackPieces.rooks.any()
        or whitePieces.queens.any() or blackPieces.queens.any()) {
        return false;
    }

    const auto numWhiteKnights = whitePieces.knights.count();
    const auto numWhiteBishops = whitePieces.bishops.count();

    const auto numBlackKnights = blackPieces.knights.count();
    const auto numBlackBishops = blackPieces.bishops.count();

    const bool whiteHasOnlyKing = std::cmp_equal(numWhiteKnights + numWhiteBishops, 0);
    const bool blackHasOnlyKing = std::cmp_equal(numBlackKnights + numBlackBishops, 0);

    if (not(whiteHasOnlyKing or blackHasOnlyKing))
        return false;

    if (whiteHasOnlyKing and blackHasOnlyKing)
        return true;

    // check if side without the lone king has only 1 knight/bishop

    if (whiteHasOnlyKing)
        return std::cmp_equal(numBlackKnights + numBlackBishops, 1);

    return std::cmp_equal(numWhiteKnights + numWhiteBishops, 1);
}

auto Position::is_draw() const -> bool
{
    if (is_threefold_repetition() or is_draw_by_insufficient_material())
        return true;

    if (moves::any_legal_moves(*this))
        return std::cmp_greater_equal(halfmoveClock, 100); // fifty-move draw

    return not is_check(); // stalemate
}

auto Position::get_result() const -> std::optional<Result>
{
    if (is_draw())
        return Result::Draw;

    if (not is_checkmate())
        return std::nullopt;

    if (is_white_to_move()) {
        // White to move and we're checkmated, Black won
        return Result::BlackWon;
    }

    return Result::WhiteWon;
}

using moves::get_potentially_legal_en_passant_target_squares;

void Position::sanitize_ep_square()
{
    enPassantTargetSquare = enPassantTargetSquare
                                .and_then([this](const Square square) -> std::optional<Square> {
                                    if (not std::ranges::contains(
                                            get_potentially_legal_en_passant_target_squares(*this),
                                            square))
                                        return std::nullopt;

                                    return enPassantTargetSquare;
                                });
}

auto Position::is_illegal() const -> std::optional<std::string>
{
    // for reference, see the rules defined at https://github.com/lechmazur/ChessCounter#rules

    // each side must have exactly 1 king
    {
        if (const auto whiteKings = whitePieces.king.count();
            std::cmp_not_equal(whiteKings, 1)) {
            return std::format(
                "White has {} kings, expected 1", whiteKings);
        }

        if (const auto blackKings = blackPieces.king.count();
            std::cmp_not_equal(blackKings, 1)) {
            return std::format(
                "Black has {} kings, expected 1", blackKings);
        }
    }

    // no pawns on 1st or 8th rank
    {
        static constexpr auto outerRanksMask = board::masks::ranks::ONE | board::masks::ranks::EIGHT;

        if (const auto pawns = whitePieces.pawns | blackPieces.pawns;
            (pawns & outerRanksMask).any()) {
            return "Pawns found on 1st or 8th rank";
        }
    }

    // at most 16 pieces per side
    {
        static constexpr auto MAX_PIECES = 16uz;

        if (const auto numWhite = whitePieces.occupied.count();
            std::cmp_greater(numWhite, MAX_PIECES)) {
            return std::format(
                "White has {} pieces, expected at most {}",
                numWhite, MAX_PIECES);
        }

        if (const auto numBlack = blackPieces.occupied.count();
            std::cmp_greater(numBlack, MAX_PIECES)) {
            return std::format(
                "Black has {} pieces, expected at most {}",
                numBlack, MAX_PIECES);
        }
    }

    // at most 8 pawns, 9 queens, 10 bishops, 10 rooks, 10 knights per side
    {
        using PieceInfo = std::pair<PieceType, size_t>;

        static constexpr std::array PIECES_INFO {
            PieceInfo { PieceType::Pawn, 8uz },
            PieceInfo { PieceType::Queen, 9uz },
            PieceInfo { PieceType::Bishop, 10uz },
            PieceInfo { PieceType::Rook, 10uz },
            PieceInfo { PieceType::Knight, 10uz }
        };

        for (const auto& [type, maxNum] : PIECES_INFO) {
            if (const auto numWhite = whitePieces.get_type(type).count();
                std::cmp_greater(numWhite, maxNum)) {
                return std::format(
                    "White has {} {}s, expected at most {}",
                    numWhite, type, maxNum);
            }

            if (const auto numBlack = blackPieces.get_type(type).count();
                std::cmp_greater(numBlack, maxNum)) {
                return std::format(
                    "Black has {} {}s, expected at most {}",
                    numBlack, type, maxNum);
            }
        }
    }

    // if the other side's king is in check when it's our move, the position is illegal
    if (const auto otherColor = is_white_to_move() ? Color::Black : Color::White;
        is_side_in_check(otherColor)) {
        return std::format(
            "{} is in check during {}'s move",
            magic_enum::enum_name(otherColor),
            magic_enum::enum_name(sideToMove));
    }

    const bool hasIllegalEPSquare = enPassantTargetSquare
                                        .transform([this](const Square square) {
                                            return not std::ranges::contains(
                                                get_potentially_legal_en_passant_target_squares(*this),
                                                square);
                                        })
                                        .value_or(false);

    if (hasIllegalEPSquare)
        return std::format("Invalid EP square {}", *enPassantTargetSquare);

    // TODO: our king cannot be in check by more than 2 pieces

    return std::nullopt;
}

void Position::make_chess960_castling_move(const Move move)
{
    const bool isWhite = is_white_to_move();

    const auto squares = castling_squares(move);

    const auto rightsChanges = update_castling_rights(*this, isWhite, move);

    hash = zobrist::update_chess960_castling(*this, squares, rightsChanges);

    our_pieces().chess960_castle(squares.kingFrom, squares.kingTo, squares.rookFrom, squares.rookTo);

    // castling is never a capture or a pawn move
    ++halfmoveClock;
    threefoldChecker.push(hash);

    enPassantTargetSquare.reset();

    if (not isWhite)
        ++fullMoveCounter;

    sideToMove = isWhite ? Color::Black : Color::White;
}

} // namespace chess::game
