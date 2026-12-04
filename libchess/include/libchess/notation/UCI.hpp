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

    @param move The move to format.
    @param chess960 Controls how castling moves are written. When this is false, castling is
    written as the king's move (such as ``e1g1``). When this is true, castling is written as
    the king capturing its own rook (such as ``e1h1``), as the ``UCI_Chess960`` option requires.

    @ingroup notation
    @see from_uci()
 */
[[nodiscard]] auto to_uci(
    Move move, bool chess960 = false) -> std::string;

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
