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
    This file provides functions for converting Move objects to and from
    UCI-format @cite Meyer-Kahlen_2006 algebraic notation.

    @ingroup notation
 */

#pragma once

#include <expected>
#include <libchess/moves/Move.hpp>
#include <string>
#include <string_view>

namespace chess::game {
struct Position;
} // namespace chess::game

namespace chess::notation {

using game::Position;
using moves::Move;

/** Returns the UCI-format @cite Meyer-Kahlen_2006 algebraic notation for the given Move object.

    Castling is written the way the move is encoded: as the king's move (such as ``e1g1``) in
    a standard position, or as the king capturing its own rook (such as ``e1h1``) in a Chess960
    position. The engine puts every position into Chess960 mode when the ``UCI_Chess960``
    option is on, so castling is then always written as king-takes-rook, as the protocol requires.

    @ingroup notation
    @see from_uci()
 */
[[nodiscard]] auto to_uci(
    Move move) -> std::string;

/** Parses the UCI-format @cite Meyer-Kahlen_2006 algebraic notation string into a Move object.
    The current position is used to determine the type of the moved piece.

    Castling is accepted either as the king's move (such as ``e1g1``) or as the king
    capturing its own rook (such as ``e1h1``), so this function works both with & without
    the ``UCI_Chess960`` option.

    If the input string cannot be parsed correctly, returns an explanatory error string.

    @ingroup notation
    @see from_uci()
 */
[[nodiscard]] auto from_uci(
    const Position& position, std::string_view text)
    -> std::expected<Move, std::string>;

} // namespace chess::notation
