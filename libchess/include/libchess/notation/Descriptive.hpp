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
    This file provides functions for converting Move objects to/from descriptive notation.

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

/** Returns the (English) descriptive notation for the given Move object.

    Files are named after the pieces that start on them (``QR``, ``QN``, ``QB``,
    ``Q``, ``K``, ``KB``, ``KN``, ``KR``), & ranks are counted from the moving side's
    point of view, so White's ``P-K4`` is e4 & Black's ``P-K4`` is e5. Squares always
    use the full file name (``N-KB3``, never ``N-B3``).

    Moves are written as ``<piece>-<square>`` (``P-K4``, ``N-QB3``), & captures as
    ``<piece>x<captured piece>`` (``PxP``, ``NxB``). En passant captures are written
    like any other pawn capture, without an ``e.p.`` suffix. Castling is ``O-O`` or
    ``O-O-O``. Promotions append ``=`` & the promoted piece type (``P-K8=Q``,
    ``PxR=N``). Check is marked with a ``ch`` suffix & checkmate with ``#``
    (``Q-KR5ch``, ``QxP#``); ``#`` is used instead of "mate" so that the move stays a
    single word.

    When the plainest form of the move could also describe another legal move, the
    first of these forms that describes only the given move is used:

    -# The plain form: ``R-Q1``, ``PxP``
    -# With a qualifier for the moving piece. For pawns, this is the file the pawn
       is on (``QBPxP``). For rooks, knights & bishops, this is the side of the board
       the piece is on - ``K`` for the K, KB, KN & KR files, & ``Q`` for the others
       (``KR-Q1``, ``QNxP``). The qualifier describes where the piece is now, not
       which square it started the game on. Queens & kings never get this qualifier.
    -# For captures, with the destination square in parentheses: ``PxP(Q4)``
    -# For captures, with both the qualifier & the destination square: ``QBPxP(Q5)``
    -# With the square the piece moves from in parentheses: ``R(QR1)-Q1``,
       ``Q(KR4)xP(K7)``

    If ``printPieceTypeAsUTF8`` is true, piece types (but not file names) are printed
    as UTF8 chess symbols instead of letters. Note that from_descriptive() cannot parse
    strings created this way.

    @ingroup notation
    @see from_descriptive()
 */
[[nodiscard]] auto to_descriptive(
    const Position& position, Move move, bool printPieceTypeAsUTF8 = false)
    -> std::string;

/** Creates a move from a string in descriptive notation, such as "P-K4", "NxP",
    "KR-Q1", "O-O", etc.

    This function parses everything that to_descriptive() creates. It is also case
    insensitive, & it accepts:

    - Abbreviated file names without the board side, such as ``N-B3`` or ``RP-R4``
    - A qualifier for the captured piece, such as ``PxQP`` or ``NxKB``
    - Promotions written as ``P-K8(Q)``
    - ``+``, ``ch``, ``#``, ``mate`` & ``e.p.`` suffixes, which are ignored

    The string must describe exactly one legal move in the given position; otherwise,
    returns an explanatory error string.

    @ingroup notation
    @see to_descriptive()
 */
[[nodiscard]] auto from_descriptive(
    const Position& position, std::string_view text)
    -> std::expected<Move, std::string>;

} // namespace chess::notation
