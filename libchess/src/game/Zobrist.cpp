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
#include "game/ZobristKeys.hpp"
#include <algorithm>
#include <cstdint>
#include <functional>
#include <libchess/board/Bitboard.hpp>
#include <libchess/board/BitboardIndex.hpp>
#include <libchess/board/File.hpp>
#include <libchess/board/Pieces.hpp>
#include <libchess/board/Rank.hpp>
#include <libchess/board/Square.hpp>
#include <libchess/game/Position.hpp>
#include <libchess/moves/Move.hpp>
#include <libchess/moves/Patterns.hpp>
#include <libchess/pieces/Colors.hpp>
#include <magic_enum/magic_enum.hpp>
#include <numeric>
#include <optional>
#include <utility>

namespace chess::game::zobrist {

using board::Bitboard;
using board::File;
using pieces::Color;

namespace {

    using Hash = Position::Hash;

    [[nodiscard]] constexpr auto en_passant_key(const File file) -> Hash
    {
        return keys::EN_PASSANT_KEYS.at(std::to_underlying(file));
    }

    [[nodiscard]] constexpr auto piece_key(
        const PieceType type, const Color side, const Square square)
        -> Hash
    {
        static constexpr auto squares = static_cast<size_t>(board::NUM_SQUARES);

        const auto typeOffset = squares * std::to_underlying(type) * 2uz;
        const auto sideOffset = squares * std::to_underlying(side);

        const auto index = typeOffset + sideOffset + square.index();

        return keys::PIECE_KEYS.at(index);
    }

    template <Color Side>
    [[nodiscard, gnu::pure]] constexpr auto add_piece_positions(
        const Hash prevValue, const PieceType type, const Position& position)
        -> Hash
    {
        const auto squares = position.pieces_for<Side>().get_type(type).squares();

        // map squares to piece keys, then fold left applying ^= to prevValue
        return std::transform_reduce(
            squares.begin(), squares.end(),
            prevValue,
            std::bit_xor<> { },
            [type](const Square square) {
                return piece_key(type, Side, square);
            });
    }

    // the EP target is only hashed if one of the capturer's pawns attacks it, so that
    // positions that differ only by an EP square no pawn can capture onto get the same hash
    // (FIDE's repetition rule treats them as the same position)
    [[nodiscard, gnu::pure]] constexpr auto apply_en_passant(
        const Hash prevValue, const std::optional<Square> epSquare,
        const Position& pos, const Color capturer)
        -> Hash
    {
        if (not epSquare.has_value())
            return prevValue;

        const auto target = Bitboard::from_square(*epSquare);

        // the squares a capturing pawn could be on are the ones an enemy pawn on the target attacks
        const auto attackers = capturer == Color::White
                                 ? moves::patterns::pawn_attacks<Color::Black>(target) & pos.whitePieces.pawns
                                 : moves::patterns::pawn_attacks<Color::White>(target) & pos.blackPieces.pawns;

        if (attackers.none())
            return prevValue;

        return prevValue ^ en_passant_key(epSquare->file);
    }

} // namespace

auto CastlingRightsChanges::update_hash(Hash value) const noexcept -> Hash
{
    if (whiteKingside)
        value ^= keys::WHITE_KINGSIDE_CASTLE;

    if (whiteQueenside)
        value ^= keys::WHITE_QUEENSIDE_CASTLE;

    if (blackKingside)
        value ^= keys::BLACK_KINGSIDE_CASTLE;

    if (blackQueenside)
        value ^= keys::BLACK_QUEENSIDE_CASTLE;

    return value;
}

auto calculate(const Position& pos) -> Hash
{
    Hash value { UINT64_C(0) };

    if (pos.is_black_to_move())
        value ^= keys::BLACK_TO_MOVE;

    value = std::ranges::fold_left(
        magic_enum::enum_values<PieceType>(),
        value,
        [&pos](Hash prevValue, const PieceType type) {
            prevValue = add_piece_positions<Color::White>(prevValue, type, pos);
            return add_piece_positions<Color::Black>(prevValue, type, pos);
        });

    if (pos.whiteCastlingRights.kingside)
        value ^= keys::WHITE_KINGSIDE_CASTLE;

    if (pos.whiteCastlingRights.queenside)
        value ^= keys::WHITE_QUEENSIDE_CASTLE;

    if (pos.blackCastlingRights.kingside)
        value ^= keys::BLACK_KINGSIDE_CASTLE;

    if (pos.blackCastlingRights.queenside)
        value ^= keys::BLACK_QUEENSIDE_CASTLE;

    value = apply_en_passant(value, pos.enPassantTargetSquare, pos, pos.sideToMove);

    return value;
}

auto update(
    const Position& pos, const Move move,
    const std::optional<Square> newEPTarget,
    const CastlingRightsChanges rightsChanges)
    -> Hash
{
    auto value = pos.hash;

    value ^= keys::BLACK_TO_MOVE; // just toggle these bits in/out every other move

    // remove old EP target
    value = apply_en_passant(value, pos.enPassantTargetSquare, pos, pos.sideToMove);

    // add new EP target. A double push doesn't move any of the other side's pawns, so
    // whether they can capture onto it is the same before & after the move
    value = apply_en_passant(value, newEPTarget, pos, pos.is_white_to_move() ? Color::Black : Color::White);

    // remove moved-from square
    value ^= piece_key(move.piece(), pos.sideToMove, move.from());

    // add moved-to square
    value ^= piece_key(
        move.is_promotion() ? move.promoted_type().value() : move.piece(),
        pos.sideToMove, move.to());

    // remove captured piece
    if (pos.is_capture(move)) {
        const auto otherColor = pos.is_white_to_move() ? Color::Black : Color::White;

        if (pos.is_en_passant(move)) {
            value ^= piece_key(
                PieceType::Pawn, otherColor,
                get_en_passant_captured_square(
                    pos.enPassantTargetSquare.value(),
                    pos.is_white_to_move()));
        } else {
            const auto capturedType = pos.their_pieces().get_piece_on(move.to());

            value ^= piece_key(
                capturedType.value(), otherColor, move.to());
        }
    } else if (move.is_castling()) {
        // move the rook
        const auto rank = board::back_rank_for(pos.sideToMove);

        const bool isKingside = move.to().is_kingside();

        const Square rookFrom { .file = isKingside ? File::H : File::A, .rank = rank };
        const Square rookTo { .file = isKingside ? File::F : File::D, .rank = rank };

        value ^= piece_key(PieceType::Rook, pos.sideToMove, rookFrom);
        value ^= piece_key(PieceType::Rook, pos.sideToMove, rookTo);
    }

    value = rightsChanges.update_hash(value);

    return value;
}

auto calculate_pawns(const Position& pos) -> Hash
{
    const auto value = add_piece_positions<Color::White>(keys::NO_PAWNS, PieceType::Pawn, pos);

    return add_piece_positions<Color::Black>(value, PieceType::Pawn, pos);
}

auto update_pawns(const Position& pos, const Move move) -> Hash
{
    auto value = pos.pawnHash;

    if (move.piece() == PieceType::Pawn) {
        value ^= piece_key(PieceType::Pawn, pos.sideToMove, move.from());

        // on a promotion, the pawn leaves the pawn structure
        if (not move.is_promotion())
            value ^= piece_key(PieceType::Pawn, pos.sideToMove, move.to());
    }

    // remove a captured pawn
    const auto otherColor = pos.is_white_to_move() ? Color::Black : Color::White;

    if (pos.is_en_passant(move)) {
        value ^= piece_key(
            PieceType::Pawn, otherColor,
            get_en_passant_captured_square(
                pos.enPassantTargetSquare.value(),
                pos.is_white_to_move()));
    } else if (pos.their_pieces().pawns.test(move.to())) {
        value ^= piece_key(PieceType::Pawn, otherColor, move.to());
    }

    return value;
}

auto calculate_non_pawns(const Position& pos, const Color side) -> Hash
{
    auto value = Hash { 0 };

    for (const auto type : { PieceType::Knight, PieceType::Bishop, PieceType::Rook, PieceType::Queen, PieceType::King }) {
        value = side == Color::White
                  ? add_piece_positions<Color::White>(value, type, pos)
                  : add_piece_positions<Color::Black>(value, type, pos);
    }

    return value;
}

auto update_non_pawns(const Position& pos, const Move move, const Color side) -> Hash
{
    auto value = side == Color::White ? pos.whiteNonPawnHash : pos.blackNonPawnHash;

    if (side != pos.sideToMove) {
        // remove a captured piece. En passant only captures a pawn
        if (const auto captured = pos.their_pieces().get_piece_on(move.to());
            captured.has_value() and *captured != PieceType::Pawn) {
            value ^= piece_key(*captured, side, move.to());
        }

        return value;
    }

    if (move.piece() != PieceType::Pawn) {
        value ^= piece_key(move.piece(), side, move.from());
        value ^= piece_key(move.piece(), side, move.to());
    } else if (move.is_promotion()) {
        // the promoted piece joins the non-pawn pieces
        value ^= piece_key(move.promoted_type().value(), side, move.to());
    }

    if (move.is_castling()) {
        const auto rank = board::back_rank_for(side);

        const bool isKingside = move.to().is_kingside();

        const Square rookFrom { .file = isKingside ? File::H : File::A, .rank = rank };
        const Square rookTo { .file = isKingside ? File::F : File::D, .rank = rank };

        value ^= piece_key(PieceType::Rook, side, rookFrom);
        value ^= piece_key(PieceType::Rook, side, rookTo);
    }

    return value;
}

auto after_null_move(const Position& pos) -> Hash
{
    auto value = pos.hash;

    value ^= keys::BLACK_TO_MOVE; // just toggle these bits in/out every other move

    // remove old EP target
    value = apply_en_passant(value, pos.enPassantTargetSquare, pos, pos.sideToMove);

    return value;
}

} // namespace chess::game::zobrist
